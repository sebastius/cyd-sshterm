#!/usr/bin/env python3
"""Generate src/fonts.h: terminal fonts as CP437-indexed bitmap tables.

Every font gets 257 glyphs: the 256 CP437 code points (what the terminal stores per cell)
plus the euro sign. Each glyph is `h` bytes, one per row, leftmost pixel in bit 7.
Box drawing and block elements are drawn by the firmware, so their slots may stay empty.

Sources (all on Debian/Ubuntu by default):
  - the GLCD 5x7 font from TFT_eSPI (6x8 cell)
  - X11 misc-fixed 4x6, 6x10, 6x12, 6x13 (/usr/share/fonts/X11/misc, PCF)
  - VGA 8x14 and 8x16 (/usr/share/consolefonts/Uni2-VGA*.psf.gz, PSF1)

Run from the project dir:  python3 tools/mkfonts.py
"""
import gzip, re, struct, sys
from pathlib import Path
from PIL import PcfFontFile

HERE = Path(__file__).resolve().parent.parent
GLCD = HERE / ".pio/libdeps/cyd/TFT_eSPI/Fonts/glcdfont.c"
EURO = 0x20AC

cp437 = [ord(bytes([i]).decode("cp437")) for i in range(256)]
cp437[0] = 0x20
# CP437 1-31 and 127 are graphics in the PC set (the codec maps them to controls)
low = [0, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640,
       0x266A, 0x266B, 0x263C, 0x25BA, 0x25C4, 0x2195, 0x203C, 0xB6, 0xA7, 0x25AC, 0x21A8, 0x2191, 0x2193,
       0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC]
for i in range(1, 32):
    cp437[i] = low[i]
cp437[127] = 0x2302
wanted = cp437 + [EURO]


def glcd():
    src = GLCD.read_text()
    nums = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", src.split("{", 1)[1])]
    glyphs = []
    for c in range(256):
        cols = nums[c * 5:c * 5 + 5]
        rows = []
        for y in range(8):
            b = 0
            for x, col in enumerate(cols):
                if col & (1 << y):
                    b |= 0x80 >> x
            rows.append(b)
        glyphs.append(rows)
    # the GLCD font has no euro sign: a hand-drawn one in the same 5x7 style
    euro = [0b00111, 0b01000, 0b11110, 0b01000, 0b11110, 0b01000, 0b00111, 0]
    glyphs.append([r << 3 for r in euro])
    return 6, 8, glyphs


class Pcf(PcfFontFile.PcfFontFile):
    """PCF reader with a full Unicode encoding table (PIL's stops at 256)."""
    def __init__(self, fp):
        self.charset_encoding = "iso10646-1"
        magic = PcfFontFile.l32(fp.read(4))
        assert magic == PcfFontFile.PCF_MAGIC
        PcfFontFile.FontFile.FontFile.__init__(self)
        count = PcfFontFile.l32(fp.read(4))
        self.toc = {}
        for _ in range(count):
            t = PcfFontFile.l32(fp.read(4))
            self.toc[t] = PcfFontFile.l32(fp.read(4)), PcfFontFile.l32(fp.read(4)), PcfFontFile.l32(fp.read(4))
        self.fp = fp
        self.props = self._load_properties()
        self.metrics = self._load_metrics()
        self.bitmaps = self._load_bitmaps(self.metrics)
        fp2, fmt, i16, i32 = self._getformat(PcfFontFile.PCF_BDF_ENCODINGS)
        fc, lc, fr, lr = (i16(fp2.read(2)) for _ in range(4))
        i16(fp2.read(2))
        ncol = lc - fc + 1
        n = ncol * (lr - fr + 1)
        offs = [i16(fp2.read(2)) for _ in range(n)]
        self.enc = {}
        for k, o in enumerate(offs):
            if o != 0xFFFF:
                self.enc[((fr + k // ncol) << 8) | (fc + k % ncol)] = o


def pcf(name):
    f = Pcf(gzip.open(f"/usr/share/fonts/X11/misc/{name}.pcf.gz"))
    # cell height = PIXEL_SIZE; baseline from the tallest ASCII glyph
    h = int(f.props[b"PIXEL_SIZE"])
    asc = max(f.metrics[f.enc[c]][5] for c in range(0x21, 0x7F) if c in f.enc)
    w = f.metrics[f.enc[ord("M")]][4]
    glyphs = []
    for cp in wanted:
        ix = f.enc.get(cp)
        if ix is None:
            glyphs.append(None); continue
        xsize, ysize, left, right, width, gasc, gdesc, _ = f.metrics[ix]
        img = f.bitmaps[ix]
        rows = [0] * h
        for y in range(img.size[1]):
            for x in range(img.size[0]):
                if img.getpixel((x, y)):
                    px, py = left + x, asc - gasc + y
                    if 0 <= px < w and 0 <= py < h:
                        rows[py] |= 0x80 >> px
        glyphs.append(rows)
    return w, h, glyphs


def psf(name):
    d = gzip.open(f"/usr/share/consolefonts/{name}.psf.gz").read()
    assert d[:2] == b"\x36\x04"
    mode, h = d[2], d[3]
    n = 512 if mode & 1 else 256
    data = d[4:4 + n * h]
    table = d[4 + n * h:]
    uni = {}
    g = 0; i = 0
    while g < n and i + 1 < len(table):
        v = struct.unpack_from("<H", table, i)[0]; i += 2
        if v == 0xFFFF:
            g += 1
        elif v == 0xFFFE:      # start of multi-codepoint sequences: skip to the end of this glyph
            while struct.unpack_from("<H", table, i)[0] != 0xFFFF:
                i += 2
        else:
            uni.setdefault(v, g)
    glyphs = []
    for cp in wanted:
        gi = uni.get(cp)
        glyphs.append(None if gi is None else list(data[gi * h:(gi + 1) * h]))
    return 8, h, glyphs


FONTS = [  # (id, label, loader)
    ("f4x6", "4x6", lambda: pcf("4x6")),
    ("f6x8", "6x8", glcd),
    ("f6x10", "6x10", lambda: pcf("6x10")),
    ("f6x12", "6x12", lambda: pcf("6x12")),
    ("f6x13", "6x13", lambda: pcf("6x13")),
    ("fvga14", "VGA 8x14", lambda: psf("Uni2-VGA14")),
    ("fvga16", "VGA 8x16", lambda: psf("Uni2-VGA16")),
]

out = ["// Generated by tools/mkfonts.py - do not edit.", "#pragma once", "#include <stdint.h>", "",
       "struct TermFont { const char *name; uint8_t w, h; const uint8_t *bits; };", ""]
entries = []
for ident, label, load in FONTS:
    w, h, glyphs = load()
    missing = [i for i, gl in enumerate(glyphs) if gl is None and not (176 <= i <= 223)]
    print(f"{label:9} {w}x{h}: {len(glyphs) - len(missing) - 48}/{len(glyphs) - 48} glyphs"
          f"{' (missing: ' + ' '.join(chr(wanted[i]) for i in missing) + ')' if missing else ''}", file=sys.stderr)
    flat = []
    for gl in glyphs:
        flat += gl if gl else [0] * h
    out.append(f"static const uint8_t {ident}_bits[{len(flat)}] = {{")
    for k in range(0, len(flat), 24):
        out.append("  " + ", ".join(f"0x{b:02X}" for b in flat[k:k + 24]) + ",")
    out.append("};")
    entries.append(f'  {{"{label}", {w}, {h}, {ident}_bits}},')
out += ["", "const TermFont termFonts[] = {"] + entries + ["};",
        "const int NFONTS = sizeof(termFonts) / sizeof(termFonts[0]);",
        "const int GLYPH_EURO = 256;   // index of the euro sign in every table", ""]
(HERE / "src/fonts.h").write_text("\n".join(out))
print("src/fonts.h written", file=sys.stderr)
