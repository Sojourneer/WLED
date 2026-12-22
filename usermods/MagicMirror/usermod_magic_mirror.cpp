#include "wled.h"
#include <ctype.h>
#include <stdlib.h>
#include "faces.h"

// NOTE: This is just a cut-paste of HexMask, and needs modification for MagicMirror

#define HACK_MATRIX_WIDTH strip.getSegment(0).width()
#define HACK_MATRIX_HEIGHT strip.getSegment(0).height()

class MagicMirror : public Usermod {
  private:
    static constexpr uint8_t MAX_FRAMES = 16;
    static constexpr uint8_t MAX_COLS = 16;
    static constexpr size_t MAX_CSV_LENGTH = 2047;

    bool enabled = true;
    // Comma separates frames; spaces separate columns within each frame
    // Default: Block 'M' followed by '-' on a 10x10 grid
    char hexCsv[MAX_CSV_LENGTH + 1] = "FFC0 FFC0 6000 3000 1800 1800 3000 6000 FFC0 FFC0, "
      "0000 0C00 0C00 0C00 0C00 0C00 0C00 0C00 0C00 0000, "
      "C000 C000 C000 C000 FFC0 FFC0 C000 C000 C000 C000, "
      "0000 C0C0 C0C0 C0C0 FFC0 FFC0 C0C0 C0C0 C0C0 0000, "
      "2100 6180 C0C0 C0C0 C0C0 C0C0 C0C0 E1C0 7F80 3F00";
    uint16_t holdMs = 1500; // Hold time for a frame, including fade time
    uint16_t fadeMs = 500;  // Part of the hold time dedicated to fading between frames

    uint16_t frames[MAX_FRAMES][MAX_COLS] = {}; // assumes each column fits within uint16_t (16 rows)
    uint8_t frameCols[MAX_FRAMES] = {};
    uint8_t frameCount = 0;
    uint8_t prevFrameIdx = 0;
    uint8_t targetFrameIdx = 0;
    unsigned long lastStepTime = 0;
    bool fading = false;

    // Validate before writing so an invalid update cannot replace the active frames.
    bool parseCsv(const char* csv, bool store) {
      uint8_t count = 0;
      uint8_t cols = 0;
      const char* p = csv;
      while (*p) {
        if (isspace((unsigned char)*p)) {
          p++;
          continue;
        }
        if (*p == ',') {
          if (cols) {
            if (store) frameCols[count] = cols;
            count++;
            cols = 0;
          }
          p++;
          continue;
        }
        // neither a space nor a comma, must be a hex digit
        if (count >= MAX_FRAMES || cols >= MAX_COLS || !isxdigit((unsigned char)*p)) return false;
        char* end;
        unsigned long value = strtoul(p, &end, 16);
        if (end == p || value > 0xFFFFUL || (*end && *end != ',' && !isspace((unsigned char)*end))) return false;
        // successfully parsed a hex value, store it if needed
        //NOTE: no check for valid value within the #of rows (aka matrix height).
        //   The rendering code just ignores bits beyond the matrix height and width.
        if (store) frames[count][cols] = (uint16_t)value;
        cols++;
        p = end;
      }
      if (cols) {
        if (store) frameCols[count] = cols;
        count++;
      }
      if (store) frameCount = count;
      return true;
    }

    // Look up a bit in a horizontally centered frame; rows beyond 16 are background.
    bool framePixel(uint8_t frame, uint16_t x, uint16_t y, uint16_t w, uint16_t h) const {
      uint8_t bitWidth = h <= 8 ? 8 : 16;
      if (y >= bitWidth) return false;
      uint16_t startX = w > frameCols[frame] ? (w - frameCols[frame]) / 2 : 0;
      if (x < startX || x - startX >= frameCols[frame]) return false;
      return (frames[frame][x - startX] & ((bitWidth == 8 ? 0x80U : 0x8000U) >> y)) != 0;
    }

  public:
    void setup() override {
      parseCsv(hexCsv, true);
      prevFrameIdx = targetFrameIdx = 0;
      fading = false;
      lastStepTime = millis();
    }

    void loop() override {
      uint16_t w = HACK_MATRIX_WIDTH;
      uint16_t h = HACK_MATRIX_HEIGHT;
      if (!enabled || w == 0 || h == 0 || frameCount == 0) return;

      // Determine the active expression based on blinking and visitor proximity
      // Randomly including it here
      uint8_t activeExpr = isBlinking ? EXPR_BLINK : (visitorClose ? EXPR_SURPRISED : EXPR_NEUTRAL);

      unsigned long now = millis();
      unsigned long elapsed = now - lastStepTime;

      if (!fading && elapsed >= holdMs) {
        prevFrameIdx = targetFrameIdx;
        targetFrameIdx = (targetFrameIdx + 1) % frameCount;
        fading = true;
        lastStepTime = now;
      } else if (fading && elapsed >= fadeMs) {
        prevFrameIdx = targetFrameIdx;
        fading = false;
        lastStepTime = now;
      }
    }

    // Interpolate the two frame bits directly while composing the segment colors.
    void handleOverlayDraw() override {
      if (!enabled || frameCount == 0) return;
      uint16_t w = HACK_MATRIX_WIDTH;
      uint16_t h = HACK_MATRIX_HEIGHT;
      if (w == 0 || h == 0 || strip.getSegmentsNum() < 3) return;

      uint8_t fadeProgress = 255;
      if (fading && fadeMs > 0) {
        unsigned long elapsed = millis() - lastStepTime;
        fadeProgress = (elapsed >= fadeMs) ? 255 : (uint8_t)((elapsed * 255UL) / fadeMs);
      }

      Segment& fgSeg = strip.getSegment(1);
      Segment& bgSeg = strip.getSegment(2);

      for (uint16_t x = 0; x < w; x++) {
        for (uint16_t y = 0; y < h; y++) {
          bool prev = framePixel(prevFrameIdx, x, y, w, h);
          bool target = framePixel(targetFrameIdx, x, y, w, h);
          // if frame unchanged, use the bit as is
          // if frame changed, interpolate between previous and target frame based on fade progress
          uint8_t alpha = prev == target
            ? (prev ? 255 : 0)
            : (target ? fadeProgress : 255 - fadeProgress);

          uint32_t bg = bgSeg.getPixelColorXY(x, y);
          uint32_t fg = fgSeg.getPixelColorXY(x, y);
          // alpha=0 means fully background, alpha=255 means fully foreground
          strip.setPixelColorXY(x, y, color_blend(bg, fg, alpha));
        }
      }
    }

    void addToConfig(JsonObject& root) override {
      JsonObject top = root.createNestedObject(F("HexMask"));
      top[F("enabled")] = enabled;
      top[F("hexCsv")] = hexCsv;
      top[F("holdMs")] = holdMs;
      top[F("fadeMs")] = fadeMs;
    }

    bool readFromConfig(JsonObject& root) override {
      JsonObject top = root[F("HexMask")];
      if (top.isNull()) return false;
      const char* csv = top[F("hexCsv")] | (const char*)nullptr;
      if (csv) {
        size_t length = strnlen(csv, sizeof(hexCsv));
        if (length >= sizeof(hexCsv) || !parseCsv(csv, false)) {
          DEBUG_PRINTLN(F("HexMask: invalid CSV or frame limit exceeded"));
          return false;
        }
        memcpy(hexCsv, csv, length + 1);
      }
      enabled = top[F("enabled")] | enabled;
      holdMs = top[F("holdMs")] | holdMs;
      fadeMs = top[F("fadeMs")] | fadeMs;

      parseCsv(hexCsv, true);
      prevFrameIdx = targetFrameIdx = 0;
      fading = false;
      lastStepTime = millis();
      return true;
    }

    void addToJsonState(JsonObject& root) {
      JsonObject usermod = root["MagicMirror"];
      if (usermod.isNull()) usermod = root.createNestedObject("MagicMirror");
      usermod["enabled"] = enabled;
    }
    
    void readFromJsonState(JsonObject& root) {
      JsonObject usermod = root["MagicMirror"];
      if (!usermod.isNull()) {
        enabled = usermod["enabled"] | enabled;
      }
    }

    uint16_t getId() override {
      return USERMOD_ID_MAGIC_MIRROR;
    }
};

static MagicMirror magic_mirror_usermod;
REGISTER_USERMOD(magic_mirror_usermod);
// AI: end
