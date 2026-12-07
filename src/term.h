// Small VT100/xterm emulator: cell buffer, escape parser, Unicode -> CP437 mapping, glyph drawing.
// Font and colour theme can change at runtime (applyFont / applyTheme).
#pragma once
#include <algorithm>
#include "fonts.h"

extern TFT_eSPI tft;
void sendToHost(const char *s, int n);

// ---------- geometry ----------
const int STATUS_H = 8;                  // status bar along the bottom (6x8 font)
const int TERM_AREA_H = 240 - STATUS_H;
const int MAXC = 80, MAXR = 38;          // largest grid (4x6 font)
const TermFont *curFont = &termFonts[1];
int CW = 6, CH = 8, COLS = 53, ROWS = 29, TERM_H = ROWS * CH;

struct Cell { uint16_t c; uint16_t fg, bg; bool rev; };   // c: CP437 glyph (0-255), GLYPH_EURO, or drawn (>= 0x2500)
Cell scr[MAXR][MAXC];
bool dirty[MAXR][MAXC];

const uint16_t ansi[16] = {
  TFT_BLACK, 0xA800, 0x0540, 0xAA80, 0x0015, 0xA815, 0x0555, 0xAD55,
  0x52AA, 0xFAAA, 0x57EA, 0xFFEA, 0x52BF, 0xFABF, 0x57FF, TFT_WHITE};
const uint16_t DEF_FG = 0xAD55, DEF_BG = TFT_BLACK;

// Palettes for the "Kleur" theme. Cells keep the VGA colours above; they are swapped on output.
constexpr uint16_t RGB(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}
const int NPAL = 4;
const char *const paletteNames[NPAL] = {"VGA", "xterm", "Tango", "Solarized"};
const uint16_t palettes[NPAL][16] = {
  {TFT_BLACK, 0xA800, 0x0540, 0xAA80, 0x0015, 0xA815, 0x0555, 0xAD55,
   0x52AA, 0xFAAA, 0x57EA, 0xFFEA, 0x52BF, 0xFABF, 0x57FF, TFT_WHITE},
  {RGB(0x000000), RGB(0xcd0000), RGB(0x00cd00), RGB(0xcdcd00), RGB(0x0000ee), RGB(0xcd00cd), RGB(0x00cdcd), RGB(0xe5e5e5),
   RGB(0x7f7f7f), RGB(0xff0000), RGB(0x00ff00), RGB(0xffff00), RGB(0x5c5cff), RGB(0xff00ff), RGB(0x00ffff), RGB(0xffffff)},
  {RGB(0x000000), RGB(0xcc0000), RGB(0x4e9a06), RGB(0xc4a000), RGB(0x3465a4), RGB(0x75507b), RGB(0x06989a), RGB(0xd3d7cf),
   RGB(0x555753), RGB(0xef2929), RGB(0x8ae234), RGB(0xfce94f), RGB(0x729fcf), RGB(0xad7fa8), RGB(0x34e2e2), RGB(0xeeeeec)},
  {RGB(0x002b36), RGB(0xdc322f), RGB(0x859900), RGB(0xb58900), RGB(0x268bd2), RGB(0xd33682), RGB(0x2aa198), RGB(0x93a1a1),
   RGB(0x586e75), RGB(0xcb4b16), RGB(0x859900), RGB(0xb58900), RGB(0x268bd2), RGB(0x6c71c4), RGB(0x2aa198), RGB(0xfdf6e3)},
};
uint16_t palMap(uint16_t c) {
  if (paletteIdx == 0 || paletteIdx >= NPAL) return c;
  for (int i = 0; i < 16; i++) if (c == ansi[i]) return palettes[paletteIdx][i];
  return c;
}

// ---------- colour theme ----------
// Monochrome themes map every colour to a shade of one tint by its brightness (phosphor look).
bool mono = true;
uint8_t tintR = 51, tintG = 255, tintB = 51;
float tintGain = 1.0f;   // >1 drives normal text to full strength (orange looks far dimmer than green)
void applyTheme(uint8_t t) {
  mono = t != 0;
  tintGain = (t == 1 || t == 4) ? 1.13f : t == 5 ? 1.05f : 1.0f;   // orange, red and blue look dimmer
  switch (t) {
    case 1: tintR = 255; tintG = 72;  tintB = 0;   break;   // amber, deep orange
    case 2: tintR = 51;  tintG = 255; tintB = 51;  break;   // green P1, #33FF33
    case 3: tintR = 225; tintG = 230; tintB = 255; break;   // white P4
    case 4: tintR = 255; tintG = 20;  tintB = 0;   break;   // red: no blue at all, or it turns pink
    case 5: tintR = 80;  tintG = 150; tintB = 255; break;   // blue
  }
}
uint16_t tint(float l) {
  l *= tintGain;
  return tft.color565(std::min(255.0f, tintR * l), std::min(255.0f, tintG * l), std::min(255.0f, tintB * l));
}
uint16_t monoShade(uint16_t c, bool isFg) {
  if (c == TFT_BLACK && !isFg) return TFT_BLACK;
  float r = (c >> 11) / 31.0f, g = ((c >> 5) & 0x3F) / 63.0f, b = (c & 0x1F) / 31.0f;
  float l = 0.30f * r + 0.59f * g + 0.11f * b;
  if (c == DEF_FG) l = 0.82f;                       // normal text: slightly dimmer than bold/white
  l = isFg ? 0.40f + 0.60f * l : 0.65f * l;          // keep dark foregrounds readable, backgrounds subdued
  return tint(l);
}
uint16_t outFg(uint16_t c) { return mono ? monoShade(c, true) : palMap(c); }
uint16_t outBg(uint16_t c) { return mono ? monoShade(c, false) : palMap(c); }
uint16_t uiFg() { return mono ? tint(1.0f) : TFT_WHITE; }          // menu / status colours
uint16_t uiDim() { return mono ? tint(0.20f) : 0x2104; }
uint16_t uiMid() { return mono ? tint(0.45f) : 0x6B4D; }

// ---------- terminal state ----------
int cx = 0, cy = 0, savedX = 0, savedY = 0;
bool wrapPending = false, cursorOn = true;
bool appCursor = false;   // DECCKM (ESC [?1h): cursor keys must be sent as ESC O x
int top = 0, bot = ROWS - 1;            // scroll region
uint16_t fg = DEF_FG, bg = DEF_BG;
int fgIdx = -1; bool bold = false, rev = false;
int drawnCx = -1, drawnCy = -1;

void markAll(int r0, int r1) { for (int r = r0; r <= r1; r++) for (int c = 0; c < COLS; c++) dirty[r][c] = true; }
void clearCells(int r, int c0, int c1) {
  for (int c = c0; c <= c1 && c < COLS; c++) { scr[r][c] = {' ', fg, bg, false}; dirty[r][c] = true; }
}
void scrollUp(int n = 1) {
  while (n--) {
    memmove(&scr[top][0], &scr[top + 1][0], sizeof(Cell) * MAXC * (bot - top));
    clearCells(bot, 0, COLS - 1);
  }
  markAll(top, bot);
}
void scrollDown(int n = 1) {
  while (n--) {
    memmove(&scr[top + 1][0], &scr[top][0], sizeof(Cell) * MAXC * (bot - top));
    clearCells(top, 0, COLS - 1);
  }
  markAll(top, bot);
}
void lineFeed() { if (cy == bot) scrollUp(); else if (cy < ROWS - 1) cy++; }
void resetTerm() {
  fg = DEF_FG; bg = DEF_BG; fgIdx = -1; bold = rev = false;
  top = 0; bot = ROWS - 1; cx = cy = 0; wrapPending = false; cursorOn = true;
  for (int r = 0; r < ROWS; r++) clearCells(r, 0, COLS - 1);
}

// Switch font: the grid changes size, the visible text is kept where it fits.
void applyFont(int idx) {
  if (idx < 0 || idx >= NFONTS) idx = 1;
  int oldC = COLS, oldR = ROWS;
  curFont = &termFonts[idx];
  CW = curFont->w; CH = curFont->h;
  COLS = std::min(320 / CW, MAXC); ROWS = std::min(TERM_AREA_H / CH, MAXR); TERM_H = ROWS * CH;
  uint16_t sfg = fg, sbg = bg; fg = DEF_FG; bg = DEF_BG;
  int shift = cy - (ROWS - 1);                      // keep the cursor line on screen
  if (shift > 0) {
    memmove(&scr[0][0], &scr[shift][0], sizeof(Cell) * MAXC * (oldR - shift));
    for (int r = oldR - shift; r < MAXR; r++) clearCells(r, 0, MAXC - 1);
    cy -= shift; savedY = std::max(0, savedY - shift);
    oldR -= shift;
  }
  for (int r = 0; r < ROWS; r++) clearCells(r, r < oldR ? oldC : 0, COLS - 1);   // newly exposed cells
  fg = sfg; bg = sbg;
  cx = std::min(cx, COLS - 1); cy = std::min(cy, ROWS - 1);
  savedX = std::min(savedX, COLS - 1); savedY = std::min(savedY, ROWS - 1);
  top = 0; bot = ROWS - 1; wrapPending = false;
  markAll(0, ROWS - 1);
}

void putChar(uint16_t ch) {
  if (wrapPending) { cx = 0; lineFeed(); wrapPending = false; }
  scr[cy][cx] = {ch, fg, bg, rev}; dirty[cy][cx] = true;
  if (cx == COLS - 1) wrapPending = true; else cx++;
}

uint16_t color256(int n) {
  if (n < 16) return ansi[n];
  if (n >= 232) { uint8_t v = 8 + (n - 232) * 10; return tft.color565(v, v, v); }
  n -= 16; const uint8_t lv[] = {0, 95, 135, 175, 215, 255};
  return tft.color565(lv[n / 36], lv[(n / 6) % 6], lv[n % 6]);
}

// ---------- escape sequence parser ----------
enum { S_NORM, S_ESC, S_CSI, S_OSC, S_OSC_ESC, S_CHARSET, S_CHARSET_G0 } st = S_NORM;
bool decGfx = false;   // G0 = DEC special graphics (ESC ( 0)
int par[16], npar; bool priv;
uint32_t utfCp; int utfLeft = 0;

void sgr() {
  if (npar == 0) npar = 1, par[0] = 0;
  for (int i = 0; i < npar; i++) {
    int p = par[i];
    if (p == 0) { fg = DEF_FG; bg = DEF_BG; fgIdx = -1; bold = rev = false; }
    else if (p == 1) { bold = true; if (fgIdx >= 0 && fgIdx < 8) fg = ansi[fgIdx + 8]; else if (fgIdx < 0) fg = TFT_WHITE; }
    else if (p == 22) { bold = false; fg = fgIdx >= 0 ? ansi[fgIdx] : DEF_FG; }
    else if (p == 7) rev = true;
    else if (p == 27) rev = false;
    else if (p >= 30 && p <= 37) { fgIdx = p - 30; fg = ansi[fgIdx + (bold ? 8 : 0)]; }
    else if (p == 39) { fgIdx = -1; fg = bold ? TFT_WHITE : DEF_FG; }
    else if (p >= 40 && p <= 47) bg = ansi[p - 40];
    else if (p == 49) bg = DEF_BG;
    else if (p >= 90 && p <= 97) { fgIdx = p - 90 + 8; fg = ansi[fgIdx]; }
    else if (p >= 100 && p <= 107) bg = ansi[p - 100 + 8];
    else if ((p == 38 || p == 48) && i + 1 < npar) {
      uint16_t col;
      if (par[i + 1] == 5 && i + 2 < npar) { col = color256(par[i + 2]); i += 2; }
      else if (par[i + 1] == 2 && i + 4 < npar) { col = tft.color565(par[i + 2], par[i + 3], par[i + 4]); i += 4; }
      else continue;
      if (p == 38) { fg = col; fgIdx = 99; } else bg = col;
    }
  }
}

void csi(char f) {
  int p0 = npar > 0 ? par[0] : 0, p1 = npar > 1 ? par[1] : 0;
  int n = p0 ? p0 : 1;
  if (priv) {
    if (f == 'h' || f == 'l') for (int i = 0; i < npar; i++) {
      if (par[i] == 25) cursorOn = (f == 'h');
      if (par[i] == 1) appCursor = (f == 'h');
      if (par[i] == 1049 || par[i] == 47 || par[i] == 1047) { resetTerm(); }
    }
    return;
  }
  wrapPending = false;
  switch (f) {
    case 'A': cy = std::max(cy - n, cy >= top ? top : 0); break;
    case 'B': cy = std::min(cy + n, cy <= bot ? bot : ROWS - 1); break;
    case 'C': cx = std::min(cx + n, COLS - 1); break;
    case 'D': cx = std::max(cx - n, 0); break;
    case 'E': cx = 0; cy = std::min(cy + n, ROWS - 1); break;
    case 'F': cx = 0; cy = std::max(cy - n, 0); break;
    case 'G': case '`': cx = constrain(n - 1, 0, COLS - 1); break;
    case 'd': cy = constrain(n - 1, 0, ROWS - 1); break;
    case 'H': case 'f': cy = constrain((p0 ? p0 : 1) - 1, 0, ROWS - 1); cx = constrain((p1 ? p1 : 1) - 1, 0, COLS - 1); break;
    case 'J':
      if (p0 == 0) { clearCells(cy, cx, COLS - 1); for (int r = cy + 1; r < ROWS; r++) clearCells(r, 0, COLS - 1); }
      else if (p0 == 1) { clearCells(cy, 0, cx); for (int r = 0; r < cy; r++) clearCells(r, 0, COLS - 1); }
      else for (int r = 0; r < ROWS; r++) clearCells(r, 0, COLS - 1);
      break;
    case 'K':
      if (p0 == 0) clearCells(cy, cx, COLS - 1); else if (p0 == 1) clearCells(cy, 0, cx); else clearCells(cy, 0, COLS - 1);
      break;
    case 'L': if (cy >= top && cy <= bot) { int t = top; top = cy; scrollDown(std::min(n, bot - cy + 1)); top = t; } break;
    case 'M': if (cy >= top && cy <= bot) { int t = top; top = cy; scrollUp(std::min(n, bot - cy + 1)); top = t; } break;
    case 'S': scrollUp(n); break;
    case 'T': scrollDown(n); break;
    case 'P': n = std::min(n, COLS - cx);
      memmove(&scr[cy][cx], &scr[cy][cx + n], sizeof(Cell) * (COLS - cx - n));
      clearCells(cy, COLS - n, COLS - 1); for (int c = cx; c < COLS; c++) dirty[cy][c] = true; break;
    case '@': n = std::min(n, COLS - cx);
      memmove(&scr[cy][cx + n], &scr[cy][cx], sizeof(Cell) * (COLS - cx - n));
      clearCells(cy, cx, cx + n - 1); for (int c = cx; c < COLS; c++) dirty[cy][c] = true; break;
    case 'X': clearCells(cy, cx, cx + n - 1); break;
    case 'm': sgr(); break;
    case 'r': top = constrain((p0 ? p0 : 1) - 1, 0, ROWS - 1); bot = constrain((p1 ? p1 : ROWS) - 1, 0, ROWS - 1);
      if (top >= bot) { top = 0; bot = ROWS - 1; } cx = cy = 0; break;
    case 's': savedX = cx; savedY = cy; break;
    case 'u': cx = savedX; cy = savedY; break;
    case 'n': if (p0 == 6) { char b[16]; int l = snprintf(b, sizeof(b), "\e[%d;%dR", cy + 1, cx + 1); sendToHost(b, l); } break;
    case 'c': sendToHost("\e[?1;2c", 7); break;
  }
}

// ---------- character set ----------
// Unicode for CP437 glyphs 128-255 (the fonts are CP437 tables); 176-223 are drawn by drawGlyph instead.
const uint16_t cp437hi[128] = {
  0xC7, 0xFC, 0xE9, 0xE2, 0xE4, 0xE0, 0xE5, 0xE7, 0xEA, 0xEB, 0xE8, 0xEF, 0xEE, 0xEC, 0xC4, 0xC5,
  0xC9, 0xE6, 0xC6, 0xF4, 0xF6, 0xF2, 0xFB, 0xF9, 0xFF, 0xD6, 0xDC, 0xA2, 0xA3, 0xA5, 0x20A7, 0x192,
  0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xAA, 0xBA, 0xBF, 0x2310, 0xAC, 0xBD, 0xBC, 0xA1, 0xAB, 0xBB,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0x3B1, 0xDF, 0x393, 0x3C0, 0x3A3, 0x3C3, 0xB5, 0x3C4, 0x3A6, 0x398, 0x3A9, 0x3B4, 0x221E, 0x3C6, 0x3B5, 0x2229,
  0x2261, 0xB1, 0x2265, 0x2264, 0x2320, 0x2321, 0xF7, 0x2248, 0xB0, 0x2219, 0xB7, 0x221A, 0x207F, 0xB2, 0x25A0, 0xA0};
// Unicode for CP437 glyphs 1-31
const uint16_t cp437lo[32] = {
  0, 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C,
  0x25BA, 0x25C4, 0x2195, 0x203C, 0xB6, 0xA7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC};
// Latin-1 letters missing from CP437 fall back to their base letter (U+00C0-00FF)
const char latin1Base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";

bool isWide(uint32_t cp) {
  return (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) ||
         (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE4F) || (cp >= 0xFF00 && cp <= 0xFF60) ||
         (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x1F300 && cp <= 0x1F64F) || (cp >= 0x1F900 && cp <= 0x1F9FF) ||
         (cp >= 0x20000 && cp <= 0x3FFFD);
}
bool isZeroWidth(uint32_t cp) {
  return (cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0xFEFF;
}

uint16_t mapUnicode(uint32_t cp) {
  if (cp < 0x80) return cp;
  if (cp >= 0x2500 && cp <= 0x259F) return cp;     // box drawing + block elements: drawn
  for (int i = 0; i < 128; i++) if (cp437hi[i] == cp) return 128 + i;
  for (int i = 1; i < 32; i++) if (cp437lo[i] == cp) return i;
  if (cp == 0x2302) return 127;
  if (cp >= 0xC0 && cp <= 0xFF) return latin1Base[cp - 0xC0];
  switch (cp) {
    case 0x20AC: return GLYPH_EURO;
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return '-';
    case 0x2018: case 0x2019: case 0x201A: case 0x2032: return '\'';
    case 0x201C: case 0x201D: case 0x201E: case 0x2033: return '"';
    case 0x2026: return 0xFA;                         // ellipsis -> middle dot
    case 0x2039: return '<'; case 0x203A: return '>';
    case 0x00D7: case 0x2715: case 0x2717: case 0x2718: return 'x';
    case 0x2713: case 0x2714: return 0xFB;            // check mark -> square root sign
    case 0x25CF: case 0x2B24: case 0x26AB: return 7;  // black circle -> bullet
    case 0x25AA: case 0x25FE: case 0x25FC: return 0xFE;
    case 0x25B6: case 0x25B8: return 16; case 0x25C0: case 0x25C2: return 17;
    case 0x2260: return '!'; case 0x2022: return 7;
    case 0x00A6: return '|'; case 0x00A9: return 'c'; case 0x00AE: return 'R'; case 0x00A4: return 'o';
    case 0x00AF: return '-'; case 0x00B4: return '\''; case 0x00B8: return ','; case 0x00B9: return '1'; case 0x00B3: return '3';
    case 0x00BE: return '3'; case 0x00A8: return '"'; case 0x00AD: return '-';
  }
  return '?';
}

// DEC special graphics (ESC ( 0), as used by ncurses line drawing
uint16_t decGraphic(uint8_t b) {
  static const uint16_t t[] = {   // 0x60 .. 0x7E
    0x2666, 0x2592, '\t', '\f', '\r', '\n', 0xB0, 0xB1, '\n', 0x0B, 0x2518, 0x2510, 0x250C, 0x2514, 0x253C, 0x2500,
    0x2500, 0x2500, 0x2500, 0x2500, 0x251C, 0x2524, 0x2534, 0x252C, 0x2502, 0x2264, 0x2265, 0x3C0, 0x2260, 0xA3, 0xB7};
  if (b < 0x60 || b > 0x7E) return b;
  uint16_t u = t[b - 0x60];
  return u < 0x20 ? b : mapUnicode(u);
}

void putCodepoint(uint32_t cp) {
  if (isZeroWidth(cp)) return;
  if (isWide(cp)) { putChar('?'); putChar(' '); return; }
  putChar(mapUnicode(cp));
}

void termWrite(uint8_t b) {
  switch (st) {
    case S_NORM:
      if (utfLeft) {
        if ((b & 0xC0) == 0x80) { utfCp = (utfCp << 6) | (b & 0x3F); if (--utfLeft == 0) putCodepoint(utfCp); return; }
        utfLeft = 0;
      }
      if (b == 0x1B) { st = S_ESC; return; }
      if (b >= 0xC0) { utfLeft = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : 1; utfCp = b & (0x3F >> utfLeft); return; }
      if (b >= 0x80) return;
      switch (b) {
        case '\r': cx = 0; wrapPending = false; break;
        case '\n': case 0x0B: case 0x0C: lineFeed(); wrapPending = false; break;
        case '\b': if (cx > 0) cx--; wrapPending = false; break;
        case '\t': cx = std::min((cx / 8 + 1) * 8, COLS - 1); break;
        case 0x07: break;
        default: if (b >= 0x20) putChar(decGfx ? decGraphic(b) : b);
      }
      return;
    case S_ESC:
      st = S_NORM;
      switch (b) {
        case '[': st = S_CSI; npar = 0; par[0] = 0; priv = false; for (int &p : par) p = 0; break;
        case ']': st = S_OSC; break;
        case '(': st = S_CHARSET_G0; break;
        case ')': case '*': case '+': st = S_CHARSET; break;
        case '7': savedX = cx; savedY = cy; break;
        case '8': cx = savedX; cy = savedY; break;
        case 'D': lineFeed(); break;
        case 'E': cx = 0; lineFeed(); break;
        case 'M': if (cy == top) scrollDown(); else if (cy > 0) cy--; break;
        case 'c': resetTerm(); decGfx = false; appCursor = false; break;
      }
      return;
    case S_CHARSET: st = S_NORM; return;
    case S_CHARSET_G0: st = S_NORM; decGfx = (b == '0'); return;
    case S_OSC:
      if (b == 0x07) st = S_NORM; else if (b == 0x1B) st = S_OSC_ESC;
      return;
    case S_OSC_ESC: st = S_NORM; return;
    case S_CSI:
      if (b == '?' || b == '>' || b == '=') { priv = true; return; }
      if (b >= '0' && b <= '9') { if (npar == 0) npar = 1; par[npar - 1] = par[npar - 1] * 10 + (b - '0'); return; }
      if (b == ';') { if (npar == 0) npar = 1; if (npar < 16) npar++; return; }
      if (b >= 0x40 && b <= 0x7E) { st = S_NORM; csi(b); }
      return;
  }
}

// ---------- glyph drawing ----------
// One glyph from a font table into a w x h block (also used for the status bar and menu).
void blitGlyph(const TermFont *fnt, int x, int y, uint16_t g, uint16_t f, uint16_t b) {
  static uint16_t pix[8 * 16];
  const uint8_t *rows = fnt->bits + g * fnt->h;
  int n = 0;
  for (int j = 0; j < fnt->h; j++) {
    uint8_t r = rows[j];
    for (int i = 0; i < fnt->w; i++) pix[n++] = (r & (0x80 >> i)) ? f : b;
  }
  tft.pushImage(x, y, fnt->w, fnt->h, pix);   // setSwapBytes(true) is set in setup()
}

// Box drawing U+2500-257F: 4 chars per glyph = arms up, right, down, left: . none, l light, h heavy, d double
const char boxArms[] =
  ".l.l.h.hl.l.h.h..l.l.h.hl.l.h.h..l.l.h.hl.l.h.h..ll..hl..lh..hh...ll..lh..hl..hhll..lh..hl..hh..l..ll..hh..lh..hlll.lhl.hll.llh."
  "hlh.hhl.lhh.hhh.l.lll.lhh.lll.hlh.hlh.lhl.hhh.hh.lll.llh.hll.hlh.lhl.lhh.hhl.hhhll.lll.hlh.llh.hhl.lhl.hhh.lhh.hlllllllhlhlllhlh"
  "hlllllhlhlhlhllhhhllllhhlhhlhhlhlhhhhlhhhhhlhhhh.l.l.h.hl.l.h.h..d.dd.d..dl..ld..dd...ld..dl..ddld..dl..dd..l..dd..ld..dldl.dld."
  "ddd.l.ldd.dld.dd.dld.ldl.dddld.ddl.ldd.dldlddldldddd.ll...lll..lll.................ll....l....l....hh....h....h..h.ll.h..l.hh.l.";
// entries 0x2571-0x2573 are diagonals, drawn separately
static_assert(sizeof(boxArms) == 513, "boxArms: 128 glyphs x 4");

uint8_t armLevel(uint16_t cp, int dir) {          // dir 0 up, 1 right, 2 down, 3 left
  char c = boxArms[(cp - 0x2500) * 4 + dir];
  return c == 'l' ? 1 : c == 'h' ? 2 : c == 'd' ? 3 : 0;
}

void drawBox(int x, int y, uint16_t cp, uint16_t f) {
  if (cp >= 0x2571 && cp <= 0x2573) {
    if (cp != 0x2572) tft.drawLine(x, y + CH - 1, x + CW - 1, y, f);
    if (cp != 0x2571) tft.drawLine(x, y, x + CW - 1, y + CH - 1, f);
    return;
  }
  const int mx = (CW - 1) / 2, my = (CH - 1) / 2;  // centre pixel of the cell
  uint8_t u = armLevel(cp, 0), r = armLevel(cp, 1), d = armLevel(cp, 2), l = armLevel(cp, 3);
  // stroke positions across the line: light 1 px at centre, heavy 2 px, double two 1-px lines
  auto vx = [&](uint8_t lv, int &a, int &b) { a = lv == 3 ? mx - 1 : mx; b = lv == 3 ? mx + 2 : lv == 2 ? mx + 1 : mx; };
  auto hy = [&](uint8_t lv, int &a, int &b) { a = lv == 3 ? my - 1 : my; b = lv == 3 ? my + 2 : lv == 2 ? my + 1 : my; };
  uint8_t vl = std::max(u, d), hl = std::max(l, r);
  int vx0, vx1, hy0, hy1; vx(vl, vx0, vx1); hy(hl, hy0, hy1);
  // horizontal arms run to the far side of the vertical stroke (and vice versa) so joints close
  auto hline = [&](int x0, int x1, uint8_t lv) {
    int a, b; hy(lv, a, b);
    if (lv == 3) { tft.drawFastHLine(x + x0, y + a, x1 - x0 + 1, f); tft.drawFastHLine(x + x0, y + b, x1 - x0 + 1, f); }
    else tft.fillRect(x + x0, y + a, x1 - x0 + 1, b - a + 1, f);
  };
  auto vline = [&](int y0, int y1, uint8_t lv) {
    int a, b; vx(lv, a, b);
    if (lv == 3) { tft.drawFastVLine(x + a, y + y0, y1 - y0 + 1, f); tft.drawFastVLine(x + b, y + y0, y1 - y0 + 1, f); }
    else tft.fillRect(x + a, y + y0, b - a + 1, y1 - y0 + 1, f);
  };
  if (l) hline(0, vl ? vx1 : mx, l);
  if (r) hline(vl ? vx0 : mx, CW - 1, r);
  if (u) vline(0, hl ? hy1 : my, u);
  if (d) vline(hl ? hy0 : my, CH - 1, d);
}

void drawBlock(int x, int y, uint16_t cp, uint16_t f, uint16_t b) {
  if (cp >= 0x2591 && cp <= 0x2593) {              // shades: dither patterns
    for (int j = 0; j < CH; j++) for (int i = 0; i < CW; i++) {
      bool on = cp == 0x2591 ? ((i % 2 == 0) && (j % 2 == 0)) : cp == 0x2592 ? ((i + j) % 2 == 0) : !((i % 2 == 1) && (j % 2 == 1));
      if (on) tft.drawPixel(x + i, y + j, f);
    }
    return;
  }
  if (cp >= 0x2581 && cp <= 0x2588) { int h = (cp - 0x2580) * CH / 8; tft.fillRect(x, y + CH - h, CW, h, f); return; }
  if (cp >= 0x2589 && cp <= 0x258F) { int w = (0x2590 - cp) * CW / 8; if (w < 1) w = 1; tft.fillRect(x, y, w, CH, f); return; }
  if (cp == 0x2594) { tft.fillRect(x, y, CW, 1, f); return; }
  if (cp == 0x2595) { tft.fillRect(x + CW - 1, y, 1, CH, f); return; }
  // quadrant masks: bit 0 upper-left, 1 upper-right, 2 lower-left, 3 lower-right
  uint8_t q;
  switch (cp) {
    case 0x2580: q = 0b0011; break; case 0x2590: q = 0b1010; break;
    case 0x2596: q = 0b0100; break; case 0x2597: q = 0b1000; break; case 0x2598: q = 0b0001; break;
    case 0x2599: q = 0b1101; break; case 0x259A: q = 0b1001; break; case 0x259B: q = 0b0111; break;
    case 0x259C: q = 0b1011; break; case 0x259D: q = 0b0010; break; case 0x259E: q = 0b0110; break;
    case 0x259F: q = 0b1110; break; default: q = 0;
  }
  const int hw = CW / 2, hh = CH / 2;
  if (q & 1) tft.fillRect(x, y, hw, hh, f);
  if (q & 2) tft.fillRect(x + hw, y, CW - hw, hh, f);
  if (q & 4) tft.fillRect(x, y + hh, hw, CH - hh, f);
  if (q & 8) tft.fillRect(x + hw, y + hh, CW - hw, CH - hh, f);
}

void drawGlyph(int x, int y, uint16_t c, uint16_t f, uint16_t b) {
  if (c >= 176 && c <= 223) {                      // CP437 box/block range: draw via its Unicode code point
    static const uint16_t u[48] = {
      0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
      0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
      0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580};
    c = u[c - 176];
  }
  if (c <= GLYPH_EURO) { blitGlyph(curFont, x, y, c, f, b); return; }
  tft.fillRect(x, y, CW, CH, b);
  if (c >= 0x2500 && c <= 0x257F) drawBox(x, y, c, f);
  else if (c >= 0x2580 && c <= 0x259F) drawBlock(x, y, c, f, b);
}

void cellColors(const Cell &k, bool inv, uint16_t &f, uint16_t &b) {
  uint16_t cf = k.fg, cb = k.bg;
  if (inv && cf == cb) cf = TFT_WHITE;            // keep the cursor visible on invisible text
  if (k.rev != inv) { f = outBg(cb); b = outFg(cf); }
  else { f = outFg(cf); b = outBg(cb); }
}

bool suppressRender = false;   // the menu owns the screen: keep updating cells, don't draw them

void render() {
  if (suppressRender) return;
  tft.startWrite();
  for (int r = 0; r < ROWS; r++)
    for (int c = 0; c < COLS; c++)
      if (dirty[r][c] || (r == drawnCy && c == drawnCx)) {
        dirty[r][c] = false;
        Cell &k = scr[r][c];
        uint16_t f, b; cellColors(k, false, f, b);
        drawGlyph(c * CW, r * CH, k.c, f, b);
      }
  if (cursorOn && !wrapPending) {
    Cell &k = scr[cy][cx];
    uint16_t f, b; cellColors(k, true, f, b);
    drawGlyph(cx * CW, cy * CH, k.c, f, b);
    drawnCx = cx; drawnCy = cy;
  } else drawnCx = drawnCy = -1;
  tft.endWrite();
}

// Full repaint (after the menu or a font/theme change): also clears the unused margins.
void redrawAll() {
  tft.fillRect(0, 0, 320, TERM_AREA_H, outBg(DEF_BG));
  markAll(0, ROWS - 1);
  render();
}

void termPrint(const char *s) { while (*s) termWrite(*s++); render(); }
