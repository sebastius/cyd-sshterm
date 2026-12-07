// Status bar, touch input, the BOOT button and the settings menu (with an on-screen keyboard).
// Everything here runs in the terminal task, like all drawing and all libssh calls.
#pragma once
#include <WiFi.h>
#include "qrcode.h"             // ESP-IDF's QR code generator (esp_qrcode)
#include "icons.h"

// provided by main.cpp
extern bool reconnectReq;       // close the session (and Wi-Fi, if its settings changed) and connect again
extern bool wifiChanged;
void onGeometryChange();        // the grid size changed: tell the SSH server
String publicKeyLine();         // "ssh-ed25519 AAAA... comment"
bool generateKey();             // new ed25519 key pair, stored in NVS

// ---------- backlight ----------
const int BL_PIN = 27;
void setBacklight(int pct) { ledcWrite(BL_PIN, constrain(pct, 5, 100) * 255 / 100); }

// ---------- status bar ----------
enum ConnState { CS_WIFI, CS_SSH, CS_UP, CS_DOWN } connState = CS_WIFI;
unsigned long upSince = 0;
bool menuOpen = false;
const int STATUS_COLS = 320 / 6;
char statusShown[STATUS_COLS + 1] = "";

void drawStatus() {
  if (menuOpen) return;
  char left[64], right[32], line[STATUS_COLS + 1];
  switch (connState) {
    case CS_WIFI: snprintf(left, sizeof(left), " WiFi %s...", cfg.ssid); break;
    case CS_SSH:  snprintf(left, sizeof(left), " verbinden %s@%s", cfg.user, cfg.host); break;
    case CS_UP:   snprintf(left, sizeof(left), " \x07 %s@%s", cfg.user, cfg.host); break;
    case CS_DOWN: snprintf(left, sizeof(left), " niet verbonden: tik, of BOOT = menu"); break;
  }
  int rp = 0;
  if (connState == CS_UP) {
    unsigned long m = (millis() - upSince) / 60000;
    rp += snprintf(right + rp, sizeof(right) - rp, "%lu:%02lu  ", m / 60, m % 60);
  }
  if (WiFi.status() == WL_CONNECTED) snprintf(right + rp, sizeof(right) - rp, "%ddBm ", (int)WiFi.RSSI());
  else snprintf(right + rp, sizeof(right) - rp, "geen wifi ");
  int ll = strlen(left), rl = strlen(right);
  if (ll + rl > STATUS_COLS) ll = STATUS_COLS - rl;
  memset(line, ' ', STATUS_COLS); line[STATUS_COLS] = 0;
  memcpy(line, left, ll); memcpy(line + STATUS_COLS - rl, right, rl);
  if (!strcmp(line, statusShown)) return;
  strcpy(statusShown, line);
  uint16_t b = uiDim(), f = uiFg();
  tft.startWrite();
  for (int c = 0; c < STATUS_COLS; c++) blitGlyph(&termFonts[1], c * 6, TERM_AREA_H, (uint8_t)line[c], f, b);
  tft.fillRect(STATUS_COLS * 6, TERM_AREA_H, 320 - STATUS_COLS * 6, STATUS_H, b);
  tft.endWrite();
}
void redrawStatus() { statusShown[0] = 0; drawStatus(); }

void setState(ConnState s) { connState = s; if (s == CS_UP) upSince = millis(); drawStatus(); }

// ---------- RGB led: breathes softly in the theme colour while the SSH session is up ----------
const int LED_PIN[3] = {4, 17, 16};             // R, G, B, active-low
const float LED_GAIN[3] = {1.0f, 0.45f, 0.6f};  // green and blue are far brighter than red
const float LED_MAX = 0.35f;                    // peak brightness, of full on
const uint32_t LED_PERIOD = 4000;               // ms per breath

void ledColour(float rgb[3]) {
  if (cfg.theme == TH_COLOUR) { rgb[0] = 0.0f; rgb[1] = 0.6f; rgb[2] = 1.0f; return; }   // calm cyan-blue
  rgb[0] = tintR / 255.0f; rgb[1] = tintG / 255.0f; rgb[2] = tintB / 255.0f;
}

const uint32_t LED_FULL = 65535;                // 16-bit PWM at 1 kHz: fine steps at the dim end

void ledTask(void *) {
  float level = 0;                               // follows the target smoothly, also when fading out
  float err[3] = {0, 0, 0};                      // dithering: carry the fraction to the next update
  for (;;) {
    float ph = (millis() % LED_PERIOD) / (float)LED_PERIOD;
    float wave = 0.5f - 0.5f * cosf(2 * PI * ph);
    float target = connState == CS_UP && ledOn ? 0.12f + 0.88f * wave : 0.0f;
    level += (target - level) * 0.04f;
    float rgb[3]; ledColour(rgb);
    float k = level * LED_MAX * (0.3f + 0.7f * cfg.bright / 100.0f);   // follows the backlight a little
    for (int i = 0; i < 3; i++) {
      float v = powf(rgb[i] * LED_GAIN[i] * k, 2.2f) * LED_FULL + err[i];   // gamma: even-looking fade
      uint32_t d = (uint32_t)v;
      err[i] = v - d;
      ledcWrite(LED_PIN[i], LED_FULL - std::min(d, LED_FULL));
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void startLed() {
  for (int i = 0; i < 3; i++) { ledcAttach(LED_PIN[i], 1000, 16); ledcWrite(LED_PIN[i], LED_FULL); }   // off
  xTaskCreatePinnedToCore(ledTask, "led", 2048, nullptr, 1, nullptr, 0);
}

void tickStatus() {
  static unsigned long t = 0;
  if (millis() - t >= 2000) { t = millis(); drawStatus(); }
}

// ---------- touch ----------
bool readTouch(int &x, int &y) {   // median-of-5, same calibration as the demo
  if (tft.getTouchRawZ() < 600) return false;
  uint16_t xs[5], ys[5];
  for (int i = 0; i < 5; i++) if (!tft.getTouchRaw(&xs[i], &ys[i])) return false;
  if (tft.getTouchRawZ() < 600) return false;
  std::sort(xs, xs + 5); std::sort(ys, ys + 5);
  if (xs[3] - xs[1] > 50 || ys[3] - ys[1] > 50) return false;
  x = constrain(map(xs[2], 320, 3740, 0, 320), 0, 319);
  y = constrain(map(ys[2], 350, 3650, 0, 240), 0, 239);
  return true;
}

// One event per touch, at the first two readings that agree (the briefing's advice for new strokes).
int simX = -1, simY = -1;        // a tap injected over serial (test hook, see main.cpp)
bool simBoot = false;

bool touchPress(int &x, int &y) {
  if (simX >= 0) { x = simX; y = simY; simX = simY = -1; return true; }
  static bool held = false; static unsigned long lastSeen = 0; static int px = -100, py = -100;
  int tx, ty;
  if (!readTouch(tx, ty)) { if (held && millis() - lastSeen > 80) held = false; px = py = -100; return false; }
  lastSeen = millis();
  if (held) return false;
  bool agree = abs(tx - px) < 12 && abs(ty - py) < 12;
  px = tx; py = ty;
  if (!agree) return false;
  held = true; x = tx; y = ty;
  return true;
}
bool tapped() { int x, y; return touchPress(x, y); }
void waitTouchRelease() { int x, y; unsigned long t = millis(); while (millis() - t < 120) if (readTouch(x, y)) t = millis(); }

// ---------- BOOT button (GPIO0, low when pressed) ----------
bool bootPressed() {
  if (simBoot) { simBoot = false; return true; }
  static bool was = false; static unsigned long since = 0;
  bool down = digitalRead(0) == LOW;
  if (down != was && millis() - since > 30) { was = down; since = millis(); return down; }
  return false;
}

// ---------- menu drawing helpers ----------
// Layout: 6 px margins, a title bar with icon and rule, content from y = 30, buttons at y = 204.
struct Rect { int x, y, w, h; bool hit(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; } };

void uiText(const char *s, int x, int y, uint16_t col, uint8_t datum = TL_DATUM, int fontNo = 2, uint16_t bgc = TFT_BLACK) {
  tft.setTextDatum(datum); tft.setTextColor(col, bgc); tft.drawString(s, x, y, fontNo);
}

// mix two RGB565 colours, a = 0 (all b) .. 15 (all f)
uint16_t blend565(uint16_t f, uint16_t b, uint8_t a) {
  if (a == 0) return b;
  if (a == 15) return f;
  uint16_t r = (((f >> 11) * a + (b >> 11) * (15 - a)) / 15) << 11;
  uint16_t g = ((((f >> 5) & 63) * a + ((b >> 5) & 63) * (15 - a)) / 15) << 5;
  uint16_t bl = ((f & 31) * a + (b & 31) * (15 - a)) / 15;
  return r | g | bl;
}
void uiIcon(const Icon &ic, int x, int y, uint16_t fg, uint16_t bg = TFT_BLACK) {
  static uint16_t buf[24 * 24];
  int n = ic.size * ic.size;
  for (int i = 0; i < n; i++) buf[i] = blend565(fg, bg, (ic.a[i >> 1] >> (i & 1 ? 0 : 4)) & 15);
  tft.pushImage(x, y, ic.size, ic.size, buf);
}

// shorten to fit `w` pixels, keeping the end ("...tail") or the start ("head...")
String fit(String s, int w, bool keepEnd = false, int fontNo = 2) {
  if (tft.textWidth(s, fontNo) <= w) return s;
  while (s.length() > 1 && tft.textWidth(s + "...", fontNo) > w) s = keepEnd ? s.substring(1) : s.substring(0, s.length() - 1);
  return keepEnd ? "..." + s : s + "...";
}

// button: rounded box, optional 16 px icon in front of the label; the pair is centred (or left-aligned)
void uiButton(const Rect &r, const char *label, bool selected = false, uint8_t datum = MC_DATUM, const Icon *icon = nullptr) {
  uint16_t b = selected ? uiFg() : uiDim(), f = selected ? TFT_BLACK : uiFg();
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 6, b);
  int tw = *label ? tft.textWidth(label, 2) : 0;
  int iw = icon ? icon->size + (tw ? 6 : 0) : 0;
  int x = datum == MC_DATUM ? r.x + (r.w - iw - tw) / 2 : r.x + 10;
  int cy = r.y + r.h / 2;
  if (icon) uiIcon(*icon, x, cy - icon->size / 2, f, b);
  if (tw) uiText(label, x + iw, cy + 1, f, ML_DATUM, 2, b);
}

void uiTitle(const char *t, const Icon *icon = nullptr) {
  tft.fillScreen(TFT_BLACK);
  int x = 6;
  if (icon) { uiIcon(*icon, 6, 4, uiFg()); x = 28; }
  uiText(t, x, 12, uiFg(), ML_DATUM);
  uiText("BOOT: sluiten", 314, 12, uiMid(), MR_DATUM, 1);
  tft.drawFastHLine(6, 24, 308, uiDim());
}

// big tile for the main page: large icon and title, two lines of current values below
void uiTile(const Rect &r, const Icon &icon, const char *title, const String &l1, const String &l2) {
  uint16_t b = uiDim();
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 8, b);
  uiIcon(icon, r.x + 10, r.y + 9, uiFg(), b);
  uiText(title, r.x + 42, r.y + 21, uiFg(), ML_DATUM, 2, b);
  uiText(fit(l1, r.w - 20).c_str(), r.x + 10, r.y + 44, uiFg(), ML_DATUM, 2, b);
  uiText(fit(l2, r.w - 20, false, 1).c_str(), r.x + 10, r.y + 64, uiMid(), ML_DATUM, 1, b);
}

// label column on the display page: icon with a small caption, centred in x 6..58
void uiRowLabel(const Icon &icon, const char *t, int y, int h) {
  int top = y + (h - 28) / 2;
  uiIcon(icon, 24, top, uiFg());
  uiText(t, 32, top + 24, uiMid(), MC_DATUM, 1);
}

// ---------- menu pages ----------
enum Page { P_MAIN, P_WIFI, P_SCAN, P_SSH, P_KBD, P_KEY, P_KEYNEW, P_DISP } page = P_MAIN, kbdReturn = P_MAIN;
Settings ed;                    // working copy for the WiFi/SSH pages, saved with "Opslaan"
uint8_t openTheme, openFont;    // to see on close what changed

// main page: four tiles
const Rect mDisp = {6, 30, 151, 82}, mWifi = {163, 30, 151, 82}, mSsh = {6, 116, 151, 82}, mKey = {163, 116, 151, 82};
const Rect mReconnect = {6, 204, 151, 32}, mClose = {163, 204, 151, 32};   // same columns as the tiles
// display page
const Rect dTheme[NTHEMES] = {{62, 30, 82, 30}, {147, 30, 82, 30}, {232, 30, 82, 30},
                              {62, 64, 82, 30}, {147, 64, 82, 30}, {232, 64, 82, 30}};
const Rect dFontL = {62, 98, 36, 30}, dFontR = {278, 98, 36, 30};
const Rect dPalL = {62, 132, 36, 30}, dPalR = {278, 132, 36, 30};
const Rect dBriL = {62, 166, 36, 30}, dBriR = {154, 166, 36, 30}, dLed = {194, 166, 120, 30};
// WiFi / SSH pages
const Rect fRow[5] = {{6, 30, 308, 30}, {6, 64, 308, 30}, {6, 98, 308, 30}, {6, 132, 308, 30}, {6, 166, 308, 30}};
const Rect wSsid = {6, 30, 220, 30}, wScan = {230, 30, 84, 30};
const Rect hFp = {6, 132, 208, 30}, hForget = {218, 132, 96, 30};
char edName[33];                // working copy of the device name on the SSH page
const Rect bBack = {6, 204, 151, 32}, bSave = {163, 204, 151, 32};
// scan page
const int MAXNETS = 6;
String nets[MAXNETS]; int netRssi[MAXNETS]; bool netLock[MAXNETS]; int nNets = 0;
Rect scanRow(int i) { return {6, 30 + i * 29, 308, 26}; }

void drawMain() {
  uiTitle("Instellingen", &IC_GEAR);
  uiTile(mDisp, IC_DISPLAY_L, "Weergave", String(themeNames[cfg.theme]) + "  " + termFonts[cfg.font].name,
         String("licht ") + cfg.bright + "%, led " + (ledOn ? "aan" : "uit"));
  bool up = WiFi.status() == WL_CONNECTED;
  uiTile(mWifi, IC_WIFI_L, "WiFi", cfg.ssid,
         up ? WiFi.localIP().toString() + " " + WiFi.RSSI() + "dBm" : String("niet verbonden"));
  String cmd = strlen(cfg.cmd) ? String(cfg.cmd) : String("shell");
  int sl = cmd.lastIndexOf('/');
  if (sl >= 0) cmd = cmd.substring(sl + 1);
  uiTile(mSsh, IC_TERM_L, "SSH", String(cfg.user) + "@" + cfg.host, cmd);
  uiTile(mKey, IC_KEY_L, "Sleutel", devName, "ed25519, QR");
  uiButton(mReconnect, "Opnieuw verbinden", false, MC_DATUM, &IC_REFRESH);
  uiButton(mClose, "Sluiten", false, MC_DATUM, &IC_CLOSE);
}

// display page: theme, font, palette, backlight, led
void drawDisp() {
  uiTitle("Weergave", &IC_DISPLAY);
  char b[48];
  uiRowLabel(IC_THEME, "Thema", 30, 64);
  for (int i = 0; i < NTHEMES; i++) uiButton(dTheme[i], themeNames[i], cfg.theme == i);

  uiRowLabel(IC_FONT, "Font", 98, 30);
  uiButton(dFontL, "<"); uiButton(dFontR, ">");
  // preview: a bit of text in the real font at its real size, with name and grid size below it
  const TermFont &f = termFonts[cfg.font];
  tft.fillRect(100, 98, 176, 30, outBg(DEF_BG));
  const char *sample = "> 1.50 Club-Mate";
  int n = std::min((int)strlen(sample), 172 / f.w);
  int sx = 188 - n * f.w / 2, sy = 99 + (18 - f.h) / 2;
  tft.startWrite();
  for (int i = 0; i < n; i++) blitGlyph(&f, sx + i * f.w, sy, (uint8_t)sample[i], outFg(DEF_FG), outBg(DEF_BG));
  tft.endWrite();
  snprintf(b, sizeof(b), "%s  %dx%d", f.name, std::min(320 / f.w, MAXC), std::min(TERM_AREA_H / f.h, MAXR));
  uiText(b, 188, 127, uiMid(), BC_DATUM, 1, outBg(DEF_BG));

  // palette: name and the 16 colours (only used by the "Kleur" theme)
  uiRowLabel(IC_SWATCH, "Palet", 132, 30);
  if (cfg.theme == TH_COLOUR) {
    uiButton(dPalL, "<"); uiButton(dPalR, ">");
    uiText(paletteNames[paletteIdx], 188, 134, uiFg(), TC_DATUM, 1);
    for (int i = 0; i < 16; i++) {
      uint16_t c = palettes[paletteIdx][i];
      tft.fillRect(108 + i * 10, 146, 9, 12, c);
      if (c == palettes[paletteIdx][0]) tft.drawRect(108 + i * 10, 146, 9, 12, uiMid());   // background-coloured swatch
    }
  } else {
    uiText("alleen bij thema Kleur", 188, 148, uiMid(), MC_DATUM);
  }

  uiRowLabel(IC_SUN, "Backlight", 166, 30);
  uiButton(dBriL, "-"); uiButton(dBriR, "+");
  snprintf(b, sizeof(b), "%d%%", cfg.bright);
  uiText(b, 126, 182, uiFg(), MC_DATUM);
  uiButton(dLed, ledOn ? "LED aan" : "LED uit", ledOn, MC_DATUM, &IC_BULB);

  uiButton(mReconnect, "Terug", false, MC_DATUM, &IC_BACK);   // same 50/50 split as the main page
  uiButton(mClose, "Sluiten", false, MC_DATUM, &IC_CLOSE);
}

void drawField(const Rect &r, const char *label, const String &value) {
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 6, uiDim());
  uiText(label, r.x + 8, r.y + 4, uiMid(), TL_DATUM, 1, uiDim());
  uiText(fit(value, r.w - 16).c_str(), r.x + 8, r.y + 14, uiFg(), TL_DATUM, 2, uiDim());
}

// signal strength as four bars, right-aligned at x
void drawBars(int x, int y, int rssi, uint16_t bg) {
  int lvl = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1;
  for (int i = 0; i < 4; i++) {
    int h = 4 + i * 3;
    tft.fillRect(x - 20 + i * 5, y + 13 - h, 3, h, i < lvl ? uiFg() : uiMid());
  }
}

void drawWifi() {
  uiTitle("WiFi", &IC_WIFI);
  drawField(wSsid, "netwerk (tik om te typen)", ed.ssid);
  uiButton(wScan, "Zoek", false, MC_DATUM, &IC_SEARCH);
  drawField(fRow[1], "wachtwoord", strlen(ed.pass) ? String(std::string(strlen(ed.pass), '*').c_str()) : String("(geen)"));
  bool up = WiFi.status() == WL_CONNECTED;
  String s = up ? "Verbonden, " + WiFi.localIP().toString() : String("Niet verbonden");
  uiIcon(IC_WIFI, 8, 106, up ? uiFg() : uiMid());
  uiText(fit(s, 220).c_str(), 30, 114, up ? uiFg() : uiMid(), ML_DATUM);
  if (up) drawBars(312, 106, WiFi.RSSI(), TFT_BLACK);
  uiButton(bBack, "Terug", false, MC_DATUM, &IC_BACK);
  uiButton(bSave, "Opslaan", false, MC_DATUM, &IC_CHECK);
}

void drawScan() {
  uiTitle("Netwerk kiezen", &IC_SEARCH);
  uiText("Zoeken...", 160, 120, uiFg(), MC_DATUM);
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  nNets = 0;
  for (int i = 0; i < n && nNets < MAXNETS; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false; for (int j = 0; j < nNets; j++) if (nets[j] == s) dup = true;   // strongest first: keep one
    if (dup) continue;
    nets[nNets] = s; netRssi[nNets] = WiFi.RSSI(i); netLock[nNets] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    nNets++;
  }
  WiFi.scanDelete();
  tft.fillRect(0, 26, 320, 214, TFT_BLACK);
  if (!nNets) uiText("Geen netwerken gevonden", 160, 110, uiFg(), MC_DATUM);
  for (int i = 0; i < nNets; i++) {
    Rect r = scanRow(i);
    uiButton(r, fit(nets[i], 220).c_str(), false, ML_DATUM);
    if (netLock[i]) uiIcon(IC_LOCK, r.x + r.w - 52, r.y + 5, uiMid(), uiDim());
    drawBars(r.x + r.w - 8, r.y + 6, netRssi[i], uiDim());
  }
  uiButton(bBack, "Terug", false, MC_DATUM, &IC_BACK);
}

void drawSsh() {
  uiTitle("SSH", &IC_TERM);
  drawField(fRow[0], "host (eventueel host:poort)", ed.host);
  drawField(fRow[1], "gebruiker", ed.user);
  drawField(fRow[2], "commando (leeg = shell)", strlen(ed.cmd) ? ed.cmd : "(shell)");
  drawField(hFp, "hostkey (ed25519, SHA256)", strlen(ed.hostfp) ? ed.hostfp : "(bij verbinden opgeslagen)");
  uiButton(hForget, "Vergeet", false, MC_DATUM, &IC_TRASH);
  drawField(fRow[4], "naam van dit board (hostname, sleutelcommentaar)", edName);
  uiButton(bBack, "Terug", false, MC_DATUM, &IC_BACK);
  uiButton(bSave, "Opslaan", false, MC_DATUM, &IC_CHECK);
}

// The public key over the serial port, between marker lines so it is easy to find and copy.
bool sendPublicKey() {
  String pub = publicKeyLine();
  Serial.printf("\n[publieke sleutel]\n%s\n", pub.c_str());
  return pub.length() > 0;
}

// ---------- key page: public key as QR code and text ----------
const Rect kBack = {6, 204, 92, 32}, kSend = {102, 204, 120, 32}, kNew = {226, 204, 88, 32};
const Rect cNo = {6, 204, 150, 32}, cYes = {164, 204, 150, 32};
String keyMsg;                   // shown above the buttons (e.g. after making a new key)
const int QR_X = 6, QR_Y = 30, QR_BOX = 168;

void drawQr(esp_qrcode_handle_t q) {             // called by esp_qrcode_generate
  int n = esp_qrcode_get_size(q);
  int m = QR_BOX / (n + 4);                      // module size, with a 2-module quiet zone
  int ox = QR_X + (QR_BOX - n * m) / 2, oy = QR_Y + (QR_BOX - n * m) / 2;
  tft.fillRoundRect(QR_X, QR_Y, QR_BOX, QR_BOX, 6, uiFg());   // light = the theme's bright colour, dark = black
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      if (esp_qrcode_get_module(q, x, y)) tft.fillRect(ox + x * m, oy + y * m, m, m, TFT_BLACK);
}

void drawKey() {
  uiTitle((String("Sleutel van ") + devName).c_str(), &IC_KEY);
  String pub = publicKeyLine();
  if (!pub.length()) uiText("Sleutel onleesbaar", 160, 110, uiFg(), MC_DATUM);
  else {
    esp_qrcode_config_t qc = ESP_QRCODE_CONFIG_DEFAULT();
    qc.display_func = drawQr; qc.max_qrcode_version = 10; qc.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
    esp_qrcode_generate(&qc, pub.c_str());
    // the text beside it, 21 characters per line in the 6x8 font
    const int x0 = 184, per = 21;
    for (int i = 0, y = 32; i < (int)pub.length(); i += per, y += 11)
      uiText(pub.substring(i, i + per).c_str(), x0, y, uiFg(), TL_DATUM, 1);
    uiText("Scan de code, of", x0, 150, uiMid(), TL_DATUM, 1);
    uiText("stuur hem via de", x0, 161, uiMid(), TL_DATUM, 1);
    uiText("seriele poort.", x0, 172, uiMid(), TL_DATUM, 1);
  }
  if (keyMsg.length()) uiText(fit(keyMsg, 308).c_str(), 6, 190, uiFg(), ML_DATUM);
  uiButton(kBack, "Terug", false, MC_DATUM, &IC_BACK);
  uiButton(kSend, "Stuur pubkey", false, MC_DATUM, &IC_SEND);
  uiButton(kNew, "Nieuw", false, MC_DATUM, &IC_PLUS);
}

void drawKeyNew() {
  uiTitle("Nieuwe sleutel maken?", &IC_WARN);
  const char *t[] = {
    "Het board maakt een nieuw ed25519-",
    "sleutelpaar. De huidige sleutel is",
    "daarna weg: servers die alleen de",
    "oude kennen, laten je niet meer in.",
    "",
    "De huidige verbinding blijft open.",
    "Zet de nieuwe publieke sleutel in",
    "~/.ssh/authorized_keys op de server.",
  };
  for (int i = 0; i < 8; i++) uiText(t[i], 10, 34 + i * 20, uiFg());
  uiButton(cNo, "Annuleer", false, MC_DATUM, &IC_CLOSE);
  uiButton(cYes, "Maak nieuwe", false, MC_DATUM, &IC_KEY);
}

// ---------- on-screen keyboard ----------
char *kbdBuf; size_t kbdMax; const char *kbdLabel;
String kbdText;
int kbdMode = 0;                 // 0 lower, 1 upper, 2 symbols, 3 more symbols
const char *const kRows[4][3] = {
  {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
  {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
  {"1234567890", "-/:;()$&@", ".,?!'\"#"},
  {"[]{}#%^*+=", "_\\|~<>$&@", ".,?!'\"`"},
};
const int KY[5] = {42, 80, 118, 156, 198};
const int KH = 34;
const char kRow4[] = "._/";      // fixed keys next to the space bar

void drawKbdField() {
  tft.fillRect(0, 0, 320, 40, TFT_BLACK);
  uiText(kbdLabel, 4, 2, uiMid(), TL_DATUM, 1);
  tft.drawRoundRect(2, 12, 316, 26, 4, uiMid());
  uiText((fit(kbdText, 290, true) + "_").c_str(), 8, 17, uiFg());
}
void kbdKey(const Rect &r, const char *label, bool hl = false) { uiButton(r, label, hl); }

// key layout: returns the rect and the label/char of key k in row `row`
int kbdRowCount(int row) { return row < 3 ? strlen(kRows[kbdMode][row]) + (row == 2 ? 2 : 0) : (row == 3 ? 5 : 2); }
Rect kbdRect(int row, int k) {
  if (row == 0) return {k * 32, KY[0], 31, KH};
  if (row == 1) return {16 + k * 32, KY[1], 31, KH};
  if (row == 2) { int n = strlen(kRows[kbdMode][2]); if (k == 0) return {0, KY[2], 47, KH}; if (k == n + 1) return {272, KY[2], 48, KH};
                  return {48 + (k - 1) * 32, KY[2], 31, KH}; }
  if (row == 3) { if (k == 0) return {0, KY[3], 63, KH}; if (k == 1) return {64, KY[3], 159, KH}; return {224 + (k - 2) * 32, KY[3], 31, KH}; }
  return k == 0 ? Rect{0, KY[4], 156, 38} : Rect{164, KY[4], 156, 38};
}
String kbdLabelOf(int row, int k) {
  if (row < 2) return String(kRows[kbdMode][row][k]);
  if (row == 2) { int n = strlen(kRows[kbdMode][2]);
    if (k == 0) return kbdMode == 0 ? "Shift" : kbdMode == 1 ? "SHIFT" : kbdMode == 2 ? "#+=" : "123";
    if (k == n + 1) return "<-";
    return String(kRows[kbdMode][2][k - 1]); }
  if (row == 3) { if (k == 0) return kbdMode < 2 ? "123" : "abc"; if (k == 1) return "spatie"; return String(kRow4[k - 2]); }
  return k == 0 ? "Annuleer" : "OK";
}
void drawKbdKeys() {
  tft.fillRect(0, 40, 320, 200, TFT_BLACK);
  for (int row = 0; row < 5; row++)
    for (int k = 0; k < kbdRowCount(row); k++) kbdKey(kbdRect(row, k), kbdLabelOf(row, k).c_str(), row == 2 && k == 0 && kbdMode == 1);
}
void drawKbd() { tft.fillScreen(TFT_BLACK); drawKbdField(); drawKbdKeys(); }

void openKbd(const char *label, char *buf, size_t max) {
  kbdLabel = label; kbdBuf = buf; kbdMax = max; kbdText = buf; kbdMode = 0;
  kbdReturn = page; page = P_KBD; drawKbd();
}

void drawPage();

void kbdTouch(int x, int y) {
  for (int row = 0; row < 5; row++)
    for (int k = 0; k < kbdRowCount(row); k++) {
      Rect r = kbdRect(row, k);
      if (!r.hit(x, y)) continue;
      String l = kbdLabelOf(row, k);
      kbdKey(r, l.c_str(), true);                      // flash the key
      delay(60);
      if (row == 4) {                                  // Annuleer / OK
        if (k == 1) strlcpy(kbdBuf, kbdText.c_str(), kbdMax);
        page = kbdReturn; drawPage(); return;
      }
      if (row == 2 && k == 0) { kbdMode = kbdMode == 0 ? 1 : kbdMode == 1 ? 0 : kbdMode == 2 ? 3 : 2; drawKbdKeys(); return; }
      if (row == 3 && k == 0) { kbdMode = kbdMode < 2 ? 2 : 0; drawKbdKeys(); return; }
      if (row == 2 && k == kbdRowCount(2) - 1) { if (kbdText.length()) kbdText.remove(kbdText.length() - 1); }
      else if (kbdText.length() < kbdMax - 1) kbdText += (row == 3 && k == 1) ? String(" ") : l;
      drawKbdField();
      kbdKey(r, l.c_str());
      return;
    }
}

// ---------- page dispatch ----------
void drawPage() {
  switch (page) {
    case P_MAIN: drawMain(); break;
    case P_WIFI: drawWifi(); break;
    case P_SCAN: drawScan(); break;
    case P_SSH:  drawSsh(); break;
    case P_KBD:  drawKbd(); break;
    case P_KEY:  drawKey(); break;
    case P_KEYNEW: drawKeyNew(); break;
    case P_DISP: drawDisp(); break;
  }
}

void closeMenu();

void menuTouch(int x, int y) {
  switch (page) {
    case P_MAIN:
      if (mDisp.hit(x, y)) { page = P_DISP; drawPage(); }
      else if (mWifi.hit(x, y)) { ed = cfg; page = P_WIFI; drawPage(); }
      else if (mSsh.hit(x, y)) { ed = cfg; strlcpy(edName, devName.c_str(), sizeof(edName)); page = P_SSH; drawPage(); }
      else if (mKey.hit(x, y)) { keyMsg = ""; page = P_KEY; drawPage(); }
      else if (mReconnect.hit(x, y)) { reconnectReq = true; closeMenu(); }
      else if (mClose.hit(x, y)) closeMenu();
      break;
    case P_DISP:
      for (int i = 0; i < NTHEMES; i++)
        if (dTheme[i].hit(x, y)) { cfg.theme = i; applyTheme(i); drawPage(); return; }
      if (dFontL.hit(x, y)) { cfg.font = (cfg.font + NFONTS - 1) % NFONTS; drawDisp(); }
      else if (dFontR.hit(x, y)) { cfg.font = (cfg.font + 1) % NFONTS; drawDisp(); }
      else if (cfg.theme == TH_COLOUR && dPalL.hit(x, y)) { paletteIdx = (paletteIdx + NPAL - 1) % NPAL; saveExtras(); drawDisp(); }
      else if (cfg.theme == TH_COLOUR && dPalR.hit(x, y)) { paletteIdx = (paletteIdx + 1) % NPAL; saveExtras(); drawDisp(); }
      else if (dBriL.hit(x, y)) { cfg.bright = std::max(10, cfg.bright - 10); setBacklight(cfg.bright); drawDisp(); }
      else if (dBriR.hit(x, y)) { cfg.bright = std::min(100, cfg.bright + 10); setBacklight(cfg.bright); drawDisp(); }
      else if (dLed.hit(x, y)) { ledOn = !ledOn; saveExtras(); drawDisp(); }
      else if (mReconnect.hit(x, y)) { page = P_MAIN; drawPage(); }   // "Terug" on this page
      else if (mClose.hit(x, y)) closeMenu();
      break;
    case P_WIFI:
      if (wScan.hit(x, y)) { page = P_SCAN; drawPage(); }
      else if (wSsid.hit(x, y)) openKbd("WiFi-netwerk (SSID)", ed.ssid, sizeof(ed.ssid));
      else if (fRow[1].hit(x, y)) openKbd("WiFi-wachtwoord", ed.pass, sizeof(ed.pass));
      else if (bBack.hit(x, y)) { page = P_MAIN; drawPage(); }
      else if (bSave.hit(x, y)) {
        wifiChanged = strcmp(ed.ssid, cfg.ssid) || strcmp(ed.pass, cfg.pass);
        strlcpy(cfg.ssid, ed.ssid, sizeof(cfg.ssid)); strlcpy(cfg.pass, ed.pass, sizeof(cfg.pass));
        saveSettings(); reconnectReq = true; closeMenu();
      }
      break;
    case P_SCAN:
      for (int i = 0; i < nNets; i++) if (scanRow(i).hit(x, y)) {
        strlcpy(ed.ssid, nets[i].c_str(), sizeof(ed.ssid));
        if (!netLock[i]) ed.pass[0] = 0;
        page = P_WIFI; drawPage();
        if (netLock[i]) openKbd("WiFi-wachtwoord", ed.pass, sizeof(ed.pass));
        return;
      }
      if (bBack.hit(x, y)) { page = P_WIFI; drawPage(); }
      break;
    case P_SSH:
      if (fRow[0].hit(x, y)) openKbd("SSH-host (host of host:poort)", ed.host, sizeof(ed.host));
      else if (fRow[1].hit(x, y)) openKbd("SSH-gebruiker", ed.user, sizeof(ed.user));
      else if (fRow[2].hit(x, y)) openKbd("Commando na inloggen (leeg = shell)", ed.cmd, sizeof(ed.cmd));
      else if (hForget.hit(x, y)) { ed.hostfp[0] = 0; drawPage(); }
      else if (fRow[4].hit(x, y)) openKbd("Naam van dit board (letters, cijfers, -)", edName, sizeof(edName));
      else if (bBack.hit(x, y)) { page = P_MAIN; drawPage(); }
      else if (bSave.hit(x, y)) {
        if (strcmp(ed.host, cfg.host)) ed.hostfp[0] = 0;   // another server: its key is learned on first connect
        strlcpy(cfg.host, ed.host, sizeof(cfg.host)); strlcpy(cfg.user, ed.user, sizeof(cfg.user));
        strlcpy(cfg.cmd, ed.cmd, sizeof(cfg.cmd)); strlcpy(cfg.hostfp, ed.hostfp, sizeof(cfg.hostfp));
        String nm = cleanName(edName);
        if (nm != devName) { devName = nm; saveExtras(); wifiChanged = true; }   // re-join so DHCP gets the new name
        saveSettings(); reconnectReq = true; closeMenu();
      }
      break;
    case P_KBD: kbdTouch(x, y); break;
    case P_KEY:
      if (kBack.hit(x, y)) { page = P_MAIN; drawPage(); }
      else if (kSend.hit(x, y)) {
        keyMsg = sendPublicKey() ? "Verstuurd via de seriele poort." : "Sleutel onleesbaar.";
        tft.fillRect(0, 184, 320, 20, TFT_BLACK);
        uiText(keyMsg.c_str(), 4, 188, uiFg());
      }
      else if (kNew.hit(x, y)) { page = P_KEYNEW; drawPage(); }
      break;
    case P_KEYNEW:
      if (cNo.hit(x, y)) { page = P_KEY; drawPage(); }
      else if (cYes.hit(x, y)) {
        uiTitle("Sleutel maken..."); uiText("Even geduld", 160, 120, uiFg(), MC_DATUM);
        keyMsg = generateKey() ? "Nieuwe sleutel gemaakt en opgeslagen." : "Mislukt: oude sleutel behouden.";
        page = P_KEY; drawPage();
      }
      break;
  }
}

void openMenu() {
  menuOpen = true; suppressRender = true;
  openTheme = cfg.theme; openFont = cfg.font;
  page = P_MAIN; drawPage();
}

void closeMenu() {
  menuOpen = false; suppressRender = false;
  saveSettings();
  if (cfg.font != openFont) { applyFont(cfg.font); onGeometryChange(); }
  tft.fillScreen(TFT_BLACK);
  redrawAll();
  redrawStatus();
  waitTouchRelease();            // the touch that closed the menu must not count as a tap
}

// Call often from every loop of the terminal task. Returns true while the menu is open
// (it then handles the touch screen itself).
bool menuPoll() {
  if (bootPressed()) { if (menuOpen) closeMenu(); else openMenu(); }
  if (!menuOpen) return false;
  int x, y;
  if (touchPress(x, y)) menuTouch(x, y);
  return menuOpen;
}
