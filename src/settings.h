// Settings kept in NVS (flash), editable in the on-screen menu. First boot: defaults from secrets.h.
#pragma once
#include <Preferences.h>
#include "secrets.h"
#include "lang.h"

#ifndef SSH_CMD
#define SSH_CMD ""
#endif

enum Theme : uint8_t { TH_COLOUR, TH_AMBER, TH_GREEN, TH_WHITE, TH_RED, TH_BLUE, NTHEMES };

struct Settings {
  uint8_t theme = TH_GREEN;
  uint8_t font = 1;            // index into termFonts (1 = 6x8)
  uint8_t bright = 100;        // backlight, percent
  char ssid[33] = WIFI_SSID;
  char pass[65] = WIFI_PASS;
  char host[64] = SSH_HOST;    // host or host:port
  char user[33] = SSH_USER;
  char cmd[128] = SSH_CMD;     // empty = login shell
  char hostfp[48] = SSH_HOST_FP;  // SHA256 of the ed25519 host key; empty = trust on first use
};

Settings cfg;
const uint32_t CFG_MAGIC = 0x53534831;   // bump when Settings changes shape

// Settings added later, kept as their own keys so older settings stay valid.
bool ledOn = true;          // the breathing led
uint8_t paletteIdx = 0;     // 16-colour palette of the "Kleur" theme
String devName = "cyd-sshterm";   // hostname on the network, and the comment of the SSH key

// a valid hostname: letters, digits and '-', at most 32 characters
String cleanName(const char *in) {
  String s;
  for (const char *c = in; *c && s.length() < 32; c++) s += isalnum((unsigned char)*c) ? *c : '-';
  while (s.startsWith("-")) s.remove(0, 1);
  while (s.endsWith("-")) s.remove(s.length() - 1);
  return s.length() ? s : String("cyd-sshterm");
}

void saveExtras() {
  Preferences p;
  p.begin("sshterm", false);
  p.putBool("led", ledOn);
  p.putUChar("pal", paletteIdx);
  p.putString("name", devName);
  p.putUChar("lang", lang);
  p.end();
}

void loadSettings() {
  Preferences p;
  p.begin("sshterm", true);
  ledOn = p.getBool("led", true);
  paletteIdx = p.getUChar("pal", 0);
  devName = cleanName(p.getString("name", "cyd-sshterm").c_str());
  lang = std::min<uint8_t>(p.getUChar("lang", LANG_NL), NLANGS - 1);
  if (p.getUInt("magic", 0) == CFG_MAGIC && p.getBytesLength("cfg") == sizeof(Settings))
    p.getBytes("cfg", &cfg, sizeof(Settings));
  p.end();
}

void saveSettings() {
  Preferences p;
  p.begin("sshterm", false);
  p.putBytes("cfg", &cfg, sizeof(Settings));
  p.putUInt("magic", CFG_MAGIC);
  p.end();
}

// "host:port" -> host and port (default 22)
void splitHost(const char *in, char *host, size_t n, int &port) {
  strlcpy(host, in, n);
  port = 22;
  char *c = strrchr(host, ':');
  if (c && strchr(host, ':') == c) { port = atoi(c + 1); *c = 0; if (port <= 0) port = 22; }
}

// The SSH private key (OpenSSH format, base64), kept apart from Settings because of its size.
// First boot: the key from secrets.h. The menu can make a new one.
String sshKey;

void loadKey() {
  Preferences p;
  p.begin("sshterm", true);
  sshKey = p.getString("key", "");
  p.end();
  if (!sshKey.length()) sshKey = SSH_KEY;
}

void saveKey(const char *k) {
  Preferences p;
  p.begin("sshterm", false);
  p.putString("key", k);
  p.end();
  sshKey = k;
}
