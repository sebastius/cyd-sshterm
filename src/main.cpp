// CYD SSH terminal: Wi-Fi + libssh client + small VT100/xterm emulator on a 320x240 ILI9341.
// Input: every byte typed into the USB serial port. BOOT button: settings menu (touch screen).
// Settings (theme, font, backlight, Wi-Fi, SSH) live in NVS; secrets.h holds the defaults and the key.
#include <algorithm>
#include <Arduino.h>
#include <WiFi.h>
#include <TFT_eSPI.h>
#include "libssh_esp32.h"
#include <libssh/libssh.h>

TFT_eSPI tft;

#include "settings.h"
#include "term.h"
#include "ui.h"

bool reconnectReq = false;
bool wifiChanged = false;

// ---------- ssh ----------
ssh_session sess = nullptr;
ssh_channel chan = nullptr;

void sendToHost(const char *s, int n) { if (chan) ssh_channel_write(chan, s, n); }
void onGeometryChange() { if (chan) ssh_channel_change_pty_size(chan, COLS, ROWS); }

// "ssh-ed25519 AAAA... cyd-sshterm" for the current private key ("" on error)
String publicKeyLine() {
  ssh_key priv = nullptr, pub = nullptr; char *b64 = nullptr; String out;
  if (ssh_pki_import_privkey_base64(sshKey.c_str(), nullptr, nullptr, nullptr, &priv) == SSH_OK &&
      ssh_pki_export_privkey_to_pubkey(priv, &pub) == SSH_OK &&
      ssh_pki_export_pubkey_base64(pub, &b64) == SSH_OK)
    out = String(ssh_key_type_to_char(ssh_key_type(pub))) + " " + b64 + " " + devName;
  if (b64) ssh_string_free_char(b64);
  ssh_key_free(pub); ssh_key_free(priv);
  return out;
}

// Make a new ed25519 key pair and store it. Returns false (and keeps the old key) on error.
bool generateKey() {
  ssh_key key = nullptr; char *b64 = nullptr; bool ok = false;
  if (ssh_pki_generate(SSH_KEYTYPE_ED25519, 0, &key) == SSH_OK &&
      ssh_pki_export_privkey_base64(key, nullptr, nullptr, nullptr, &b64) == SSH_OK) {
    saveKey(b64); ok = true;
  }
  if (b64) { memset(b64, 0, strlen(b64)); ssh_string_free_char(b64); }
  ssh_key_free(key);
  return ok;
}

void closeSsh() {
  if (chan) { ssh_channel_close(chan); ssh_channel_free(chan); chan = nullptr; }
  if (sess) { ssh_disconnect(sess); ssh_free(sess); sess = nullptr; }
}

bool fail(const char *what) {
  char b[160];
  snprintf(b, sizeof(b), "\r\n\e[31m%s: %s\e[0m\r\n", what, sess ? ssh_get_error(sess) : "");
  termPrint(b); Serial.print(b);
  closeSsh();
  return false;
}

bool connectSsh() {
  char b[200], host[64]; int port;
  splitHost(cfg.host, host, sizeof(host), port);
  snprintf(b, sizeof(b), "Verbinden met %s@%s ...\r\n", cfg.user, cfg.host); termPrint(b);
  sess = ssh_new();
  if (!sess) return fail("ssh_new");
  ssh_options_set(sess, SSH_OPTIONS_HOST, host);
  ssh_options_set(sess, SSH_OPTIONS_PORT, &port);
  ssh_options_set(sess, SSH_OPTIONS_USER, cfg.user);
  long timeout = 10; ssh_options_set(sess, SSH_OPTIONS_TIMEOUT, &timeout);
  ssh_options_set(sess, SSH_OPTIONS_HOSTKEYS, "ssh-ed25519");  // the pinned fingerprint is of the ed25519 key
  if (ssh_connect(sess) != SSH_OK) return fail("connect");

  // host key: pinned, or learned on the first connection (trust on first use)
  ssh_key srv = nullptr; unsigned char *hash = nullptr; size_t hlen = 0;
  if (ssh_get_server_publickey(sess, &srv) != SSH_OK) return fail("host key");
  ssh_get_publickey_hash(srv, SSH_PUBLICKEY_HASH_SHA256, &hash, &hlen);
  ssh_key_free(srv);
  char *fp = ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, hash, hlen);  // "SHA256:xxxx"
  ssh_clean_pubkey_hash(&hash);
  char fpb[48]; strlcpy(fpb, fp ? strchr(fp, ':') + 1 : "", sizeof(fpb));
  ssh_string_free_char(fp);
  snprintf(b, sizeof(b), "Host key SHA256:%s\r\n", fpb); termPrint(b); Serial.print(b);
  if (!cfg.hostfp[0]) {
    strlcpy(cfg.hostfp, fpb, sizeof(cfg.hostfp)); saveSettings();
    termPrint("\e[33m(nieuwe server: hostkey opgeslagen)\e[0m\r\n");
  } else if (strcmp(fpb, cfg.hostfp)) {
    termPrint("\e[31mHOSTKEY KLOPT NIET - afgebroken.\e[0m\r\n"
              "Weet je zeker dat de server veranderd is: BOOT > SSH > Vergeet.\r\n");
    closeSsh(); return false;
  }

  ssh_key key = nullptr;
  if (ssh_pki_import_privkey_base64(sshKey.c_str(), nullptr, nullptr, nullptr, &key) != SSH_OK) return fail("key import");
  int rc = ssh_userauth_publickey(sess, nullptr, key);
  ssh_key_free(key);
  if (rc != SSH_AUTH_SUCCESS) return fail("auth");

  chan = ssh_channel_new(sess);
  if (!chan || ssh_channel_open_session(chan) != SSH_OK) return fail("channel");
  ssh_channel_request_env(chan, "LANG", "C.UTF-8");
  if (ssh_channel_request_pty_size(chan, "xterm", COLS, ROWS) != SSH_OK) return fail("pty");
  if (cfg.cmd[0]) {
    if (ssh_channel_request_exec(chan, cfg.cmd) != SSH_OK) return fail("exec");
  } else if (ssh_channel_request_shell(chan) != SSH_OK) return fail("shell");
  return true;
}

bool connectWifi() {
  char b[64]; snprintf(b, sizeof(b), "WiFi %s ", cfg.ssid); termPrint(b);
  WiFi.setHostname(devName.c_str());   // only takes effect while the station is off
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // modem sleep makes the supply (and backlight) flicker
  WiFi.begin(cfg.ssid, cfg.pass);
  unsigned long t0 = millis(), dot = t0;
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000 && !reconnectReq) {
    if (!menuPoll()) tickStatus();
    if (millis() - dot > 500) { dot = millis(); termPrint("."); }
    delay(20);
  }
  if (WiFi.status() != WL_CONNECTED) { termPrint("\r\n\e[31mWiFi mislukt\e[0m\r\n"); return false; }
  snprintf(b, sizeof(b), " ok, %s\r\n", WiFi.localIP().toString().c_str()); termPrint(b);
  return true;
}

// Test hook on the serial port: Ctrl+\ (0x1C) followed by
//   s          screenshot: "SHOT 320 240\n" + run-length encoded RGB565 (count byte, colour hi, lo)
//   m          press the BOOT button (menu)
//   tXXXYYY    tap at x=XXX, y=YYY (3 digits each)
void screenshot() {
  Serial.printf("SHOT 320 240\n");
  static uint16_t line[320];
  for (int y = 0; y < 240; y++) {
    tft.readRect(0, y, 320, 1, line);
    for (int x = 0; x < 320; x++) line[x] = (line[x] << 8) | (line[x] >> 8);   // readRect returns byte-swapped
    for (int x = 0; x < 320;) {
      int n = 1;
      while (x + n < 320 && n < 255 && line[x + n] == line[x]) n++;
      uint8_t rec[3] = {(uint8_t)n, (uint8_t)(line[x] >> 8), (uint8_t)line[x]};
      Serial.write(rec, 3);
      x += n;
    }
  }
  Serial.flush();
}

bool debugByte(char c) {             // true if c was consumed by the test hook
  static int st = 0; static char arg[7]; static int na = 0;
  if (st == 0) { if (c == 0x1C) { st = 1; return true; } return false; }
  if (st == 1) {
    st = 0;
    if (c == 's') screenshot();
    else if (c == 'm') simBoot = true;
    else if (c == 't') { st = 2; na = 0; }
    return true;
  }
  arg[na++] = c;                     // st == 2: collecting the tap position
  if (na == 6) { arg[6] = 0; simY = atoi(arg + 3); arg[3] = 0; simX = atoi(arg); st = 0; }
  return true;
}

// Keys typed on the serial monitor, translated for the host:
// - CRLF (as many monitors send for Enter) becomes a single CR, a lone LF becomes CR;
// - cursor keys and Home/End (ESC [ x) become ESC O x while the application asked for
//   application cursor keys (curses programs do): the monitor never sees that request.
int readSerialKeys(char *buf, int size) {
  static char prev = 0;
  static uint8_t esc = 0;            // 1: got ESC, 2: got ESC [
  static unsigned long escAt = 0;
  int k = 0;
  while (Serial.available() && k < size - 3) {
    char c = Serial.read();
    if (debugByte(c)) continue;
    if (esc == 1) {
      if (c == '[') { esc = 2; continue; }
      buf[k++] = 0x1B; esc = 0;
    } else if (esc == 2) {
      esc = 0;
      if (appCursor && strchr("ABCDHF", c)) { buf[k++] = 0x1B; buf[k++] = 'O'; buf[k++] = c; prev = c; continue; }
      buf[k++] = 0x1B; buf[k++] = '[';
    }
    if (c == 0x1B) { esc = 1; escAt = millis(); continue; }
    if (c == '\n' && prev == '\r') { prev = c; continue; }
    prev = c;
    buf[k++] = (c == '\n') ? '\r' : c;
  }
  if (esc && millis() - escAt > 50) {   // a lone Escape key: don't hold it back
    buf[k++] = 0x1B; if (esc == 2) buf[k++] = '[';
    esc = 0;
  }
  return k;
}

// Not connected: wait for a tap, a key on the serial port, or a reconnect from the menu.
void waitTap(const char *msg) {
  termPrint(msg);
  setState(CS_DOWN);
  for (;;) {
    if (reconnectReq) break;
    if (menuPoll()) { delay(10); continue; }
    char buf[64];
    if (tapped() || readSerialKeys(buf, sizeof(buf)) > 0) break;
    tickStatus(); delay(20);
  }
}

void termTask(void *) {
  libssh_begin();
  for (;;) {
    if (reconnectReq) {
      reconnectReq = false;
      if (wifiChanged) { wifiChanged = false; WiFi.disconnect(); WiFi.mode(WIFI_OFF); delay(200); }
    }
    resetTerm(); appCursor = false; decGfx = false; render();
    if (WiFi.status() != WL_CONNECTED) setState(CS_WIFI);
    if (WiFi.status() != WL_CONNECTED && !connectWifi()) { waitTap("Tik om opnieuw te proberen\r\n"); continue; }
    setState(CS_SSH);
    if (!connectSsh()) { waitTap("Tik om opnieuw te proberen\r\n"); continue; }
    setState(CS_UP);
    Serial.println("[ssh verbonden: typ hier om naar de shell te sturen]");
    char buf[512];
    while (chan && !ssh_channel_is_eof(chan) && ssh_channel_is_open(chan) && !reconnectReq) {
      int n = ssh_channel_read_nonblocking(chan, buf, sizeof(buf), 0);
      if (n < 0) break;
      if (n > 0) {
        for (int i = 0; i < n; i++) termWrite(buf[i]);
        if (n == sizeof(buf)) continue;      // more pending: render after draining
        render();
      }
      int k = readSerialKeys(buf, sizeof(buf));
      if (k) sendToHost(buf, k);
      if (!menuPoll()) tickStatus();
      if (n == 0) delay(5);
    }
    closeSsh();
    if (reconnectReq) continue;
    waitTap("\r\n\e[33m[verbinding gesloten] tik om opnieuw te verbinden\e[0m\r\n");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(4, OUTPUT); pinMode(16, OUTPUT); pinMode(17, OUTPUT);
  digitalWrite(4, 1); digitalWrite(16, 1); digitalWrite(17, 1);   // RGB led off (active-low)
  pinMode(0, INPUT_PULLUP);                                       // BOOT button
  loadSettings();
  loadKey();
  applyTheme(cfg.theme);
  tft.init(); tft.setRotation(1); tft.setSwapBytes(true); tft.fillScreen(TFT_BLACK);
  ledcAttach(BL_PIN, 20000, 8); setBacklight(cfg.bright);
  startLed();
  applyFont(cfg.font);
  resetTerm();
  redrawStatus();
  xTaskCreatePinnedToCore(termTask, "term", 48 * 1024, nullptr, 1, nullptr, 1);
}

void loop() { vTaskDelete(nullptr); }
