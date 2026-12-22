import numpy as np

GRID_W, GRID_H = 8, 8
SIZE = 16
EXPRESSIONS = ["NEUTRAL", "SURPRISED", "BLINK"]

def render_spherical_pose_col_major(gx: int, gy: int, expr: str) -> list[int]:
    # Normalized spherical gaze angles (-0.85 to +0.85 rad horizontal, -0.65 to +0.65 rad vertical)
    yaw = ((gx / (GRID_W - 1)) * 2.0 - 1.0) * 0.85
    pitch = ((gy / (GRID_H - 1)) * 2.0 - 1.0) * 0.65

    cols = []
    for px in range(SIZE):
        col_bits = 0
        # Map 16x16 pixel center onto unit sphere front hemisphere [-1.0, +1.0]
        nx = (px - 7.5) / 7.5
        for py in range(SIZE):
            ny = (py - 7.5) / 7.5
            r2 = nx * nx + ny * ny
            if r2 > 1.0:
                continue  # Outside the circular spherical projection

            nz = np.sqrt(1.0 - r2)

            # Inverse-rotate sphere surface point by (yaw, pitch) into face texture space
            rx = nx * np.cos(-yaw) + nz * np.sin(-yaw)
            rz = -nx * np.sin(-yaw) + nz * np.cos(-yaw)

            ry = ny * np.cos(-pitch) - rz * np.sin(-pitch)
            rz2 = ny * np.sin(-pitch) + rz * np.cos(-pitch)

            if rz2 <= 0:
                continue  # Behind the visible hemisphere

            # --- Feature geometry in spherical face space (rx, ry) ---
            if expr == "NEUTRAL":
                left_eye  = (abs(rx + 0.34) < 0.14) and (abs(ry + 0.22) < 0.18)
                right_eye = (abs(rx - 0.34) < 0.14) and (abs(ry + 0.22) < 0.18)
                mouth_y   = 0.34 - 0.14 * (rx * rx)  # Upward smile curve
                mouth     = (abs(rx) < 0.38) and (abs(ry - mouth_y) < 0.085)

            elif expr == "SURPRISED":
                left_eye  = ((rx + 0.34) / 0.16) ** 2 + ((ry + 0.24) / 0.22) ** 2 <= 1.0
                right_eye = ((rx - 0.34) / 0.16) ** 2 + ((ry + 0.24) / 0.22) ** 2 <= 1.0
                mouth     = (rx / 0.20) ** 2 + ((ry - 0.36) / 0.18) ** 2 <= 1.0

            elif expr == "BLINK":
                left_eye  = (abs(rx + 0.34) < 0.16) and (abs(ry + 0.20) < 0.055)
                right_eye = (abs(rx - 0.34) < 0.16) and (abs(ry + 0.20) < 0.055)
                mouth_y   = 0.34 - 0.10 * (rx * rx)
                mouth     = (abs(rx) < 0.34) and (abs(ry - mouth_y) < 0.075)

            else:
                left_eye = right_eye = mouth = False

            if left_eye or right_eye or mouth:
                # MSB (bit 15) = top row (py=0), LSB (bit 0) = bottom row (py=15)
                col_bits |= (1 << (15 - py))

        cols.append(col_bits)
    return cols


def print_ascii_preview(cols: list[int], label: str):
    print(f"\n--- {label} ---")
    for py in range(SIZE):
        line = "".join("██" if (cols[px] & (1 << (15 - py))) else "· " for px in range(SIZE))
        print(line)


def main():
    total_bytes = len(EXPRESSIONS) * GRID_W * GRID_H * 32

    with open("faces.h", "w", encoding="utf-8") as f:
        f.write("#pragma once\n")
        f.write("#include <Arduino.h>\n")
        f.write("#include <pgmspace.h>\n\n")
        f.write("// Auto-generated COLUMN-MAJOR spherical 16x16 face bitmask banks\n")
        f.write("// Each uint16_t represents column x (0..15); MSB (0x8000) = top row y=0\n")
        f.write(f"// Footprint: {total_bytes} bytes in Flash (PROGMEM), 0 bytes RAM\n\n")
        f.write("enum FaceExpr : uint8_t {\n")
        f.write("  EXPR_NEUTRAL   = 0,\n")
        f.write("  EXPR_SURPRISED = 1,\n")
        f.write("  EXPR_BLINK     = 2,\n")
        f.write("  EXPR_COUNT     = 3\n")
        f.write("};\n\n")
        f.write("constexpr uint8_t FACE_GRID_W = 8;\n")
        f.write("constexpr uint8_t FACE_GRID_H = 8;\n")
        f.write("constexpr uint8_t POSES_PER_EXPR = 64;\n\n")

        f.write(f"const uint16_t FACE_POSES[EXPR_COUNT][POSES_PER_EXPR][16] PROGMEM = {{\n")
        for e_idx, expr in enumerate(EXPRESSIONS):
            f.write(f"  // === Bank {e_idx}: {expr} ===\n")
            f.write("  {\n")
            for gy in range(GRID_H):
                for gx in range(GRID_W):
                    cols = render_spherical_pose_col_major(gx, gy, expr)
                    hex_str = ", ".join(f"0x{c:04X}" for c in cols)
                    comma = "," if (gy * GRID_W + gx) < 63 else ""
                    f.write(f"    {{ {hex_str} }}{comma} // pose {gy * GRID_W + gx:02d} (gx={gx}, gy={gy})\n")
            bank_comma = "," if e_idx < len(EXPRESSIONS) - 1 else ""
            f.write(f"  }}{bank_comma}\n")
        f.write("};\n\n")

        # Fetch an entire 16-pixel vertical column in one Flash read
        f.write("inline uint16_t getFaceColumn(uint8_t expr, uint8_t poseIdx, uint8_t x) {\n")
        f.write("  if (expr >= EXPR_COUNT || poseIdx >= POSES_PER_EXPR || x >= 16) return 0;\n")
        f.write("  return pgm_read_word(&FACE_POSES[expr][poseIdx][x]);\n")
        f.write("}\n\n")

        # Single-pixel lookup helper (MSB = y=0 top, LSB = y=15 bottom)
        f.write("inline bool isFacePixelSet(uint8_t expr, uint8_t poseIdx, uint8_t x, uint8_t y) {\n")
        f.write("  if (y >= 16) return false;\n")
        f.write("  return (getFaceColumn(expr, poseIdx, x) & (0x8000 >> y)) != 0;\n")
        f.write("}\n")

    print(f"Wrote column-major faces.h ({total_bytes} bytes in PROGMEM).")

    for expr in EXPRESSIONS:
        print_ascii_preview(render_spherical_pose_col_major(4, 4, expr), f"{expr} (Center Pose 36)")


if __name__ == "__main__":
    main()
