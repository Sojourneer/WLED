# Usermods Hybrid Position Sensor

Reads fused human position sensoer data fom Serial port

## Installation 

Add `HexMask` to `custom_usermods` in your PlatformIO environment and compile!

## Usage

Segments 0..2 are set to the same set of pixels,
with segments 1 and 2 set to alpha=0, so they function as virtual segments.

You provide a hex mask, where a bit=1 means use the foreground, and a 0 means use the background.
The hex mask is specified as a CSV of frames,
and within each frame the columns are seperated by a space.
Columns are input right-to-left, e.g. col 9 -> col, and rows are represented with row 0 as 0x80.


For example, the following hex mask input renders the letters 'M' '-' 'T' 'I' 'C':

```hexmask input
FFC0 FFC0 6000 3000 1800 1800 3000 6000 FFC0 FFC0,
0000 0C00 0C00 0C00 0C00 0C00 0C00 0C00 0C00 0000,
C000 C000 C000 C000 FFC0 FFC0 C000 C000 C000 C000,
0000 C0C0 C0C0 C0C0 FFC0 FFC0 C0C0 C0C0 C0C0 0000,
2100 6180 C0C0 C0C0 C0C0 C0C0 C0C0 E1C0 7F80 3F00
```

