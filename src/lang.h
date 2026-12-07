// User interface texts in Dutch and English. Each line: id, Dutch, English.
// Use T(S_ID) for the text in the current language; tr() for a formatted one.
#pragma once
#include <Arduino.h>

#define STRINGS(X) \
  /* status bar */ \
  X(ST_WIFI,        " WiFi %s...",                       " WiFi %s...") \
  X(ST_CONNECTING,  " verbinden %s@%s",                  " connecting %s@%s") \
  X(ST_DOWN,        " niet verbonden: tik, of BOOT = menu", " not connected: tap, or BOOT = menu") \
  X(ST_NOWIFI,      "geen wifi ",                        "no wifi ") \
  /* terminal messages */ \
  X(M_CONNECT,      "Verbinden met %s@%s ...\r\n",       "Connecting to %s@%s ...\r\n") \
  X(M_NEWHOST,      "(nieuwe server: hostkey opgeslagen)", "(new server: host key saved)") \
  X(M_BADHOST,      "HOSTKEY KLOPT NIET - afgebroken.",  "HOST KEY MISMATCH - aborted.") \
  X(M_BADHOST2,     "Weet je zeker dat de server veranderd is: BOOT > SSH > Vergeet.", \
                    "If you are sure the server changed: BOOT > SSH > Forget.") \
  X(M_WIFIFAIL,     "WiFi mislukt",                      "WiFi failed") \
  X(M_RETRY,        "Tik om opnieuw te proberen\r\n",    "Tap to try again\r\n") \
  X(M_CLOSED,       "[verbinding gesloten] tik om opnieuw te verbinden", "[connection closed] tap to reconnect") \
  X(M_PUBKEY,       "[publieke sleutel]",                "[public key]") \
  /* common */ \
  X(BOOT_CLOSE,     "BOOT: sluiten",                     "BOOT: close") \
  X(BACK,           "Terug",                             "Back") \
  X(CLOSE,          "Sluiten",                           "Close") \
  X(SAVE,           "Opslaan",                           "Save") \
  X(CANCEL,         "Annuleer",                          "Cancel") \
  X(NOT_CONNECTED,  "niet verbonden",                    "not connected") \
  /* main page */ \
  X(SETTINGS,       "Instellingen",                      "Settings") \
  X(DISPLAY,        "Weergave",                          "Display") \
  X(DISP_SUB,       "licht %d%%, led %s",                "light %d%%, led %s") \
  X(ON,             "aan",                               "on") \
  X(OFF,            "uit",                               "off") \
  X(KEY,            "Sleutel",                           "Key") \
  X(RECONNECT,      "Opnieuw verbinden",                 "Reconnect") \
  /* display page */ \
  X(THEME,          "Thema",                             "Theme") \
  X(FONT,           "Font",                              "Font") \
  X(PALETTE,        "Palet",                             "Palette") \
  X(BACKLIGHT,      "Backlight",                         "Backlight") \
  X(PAL_ONLY,       "alleen bij thema Kleur",            "only with theme Colour") \
  X(LED_ON,         "LED aan",                           "LED on") \
  X(LED_OFF,        "LED uit",                           "LED off") \
  /* wifi pages */ \
  X(W_NETWORK,      "netwerk (tik om te typen)",         "network (tap to type)") \
  X(W_SEARCH,       "Zoek",                              "Scan") \
  X(W_PASSWORD,     "wachtwoord",                        "password") \
  X(W_NONE,         "(geen)",                            "(none)") \
  X(W_CONNECTED,    "Verbonden, ",                       "Connected, ") \
  X(W_DISCONNECTED, "Niet verbonden",                    "Not connected") \
  X(W_CHOOSE,       "Netwerk kiezen",                    "Choose a network") \
  X(W_SEARCHING,    "Zoeken...",                         "Scanning...") \
  X(W_NOTHING,      "Geen netwerken gevonden",           "No networks found") \
  X(K_SSID,         "WiFi-netwerk (SSID)",               "WiFi network (SSID)") \
  X(K_PASS,         "WiFi-wachtwoord",                   "WiFi password") \
  /* ssh page */ \
  X(S_HOST,         "host (eventueel host:poort)",       "host (or host:port)") \
  X(S_USER,         "gebruiker",                         "user") \
  X(S_CMD,          "commando (leeg = shell)",           "command (empty = shell)") \
  X(S_HOSTKEY,      "hostkey (ed25519, SHA256)",         "host key (ed25519, SHA256)") \
  X(S_HOSTKEY_NONE, "(bij verbinden opgeslagen)",        "(saved when connecting)") \
  X(S_FORGET,       "Vergeet",                           "Forget") \
  X(S_NAME,         "naam van dit board (hostname, sleutelcommentaar)", "name of this board (hostname, key comment)") \
  X(K_HOST,         "SSH-host (host of host:poort)",     "SSH host (host or host:port)") \
  X(K_USER,         "SSH-gebruiker",                     "SSH user") \
  X(K_CMD,          "Commando na inloggen (leeg = shell)", "Command after login (empty = shell)") \
  X(K_NAME,         "Naam van dit board (letters, cijfers, -)", "Name of this board (letters, digits, -)") \
  /* key pages */ \
  X(Y_TITLE,        "Sleutel van %s",                    "Key of %s") \
  X(Y_UNREADABLE,   "Sleutel onleesbaar",                "Key unreadable") \
  X(Y_HINT1,        "Scan de code, of",                  "Scan the code, or") \
  X(Y_HINT2,        "stuur hem via de",                  "send it over the") \
  X(Y_HINT3,        "seriele poort.",                    "serial port.") \
  X(Y_SEND,         "Stuur pubkey",                      "Send pubkey") \
  X(Y_NEW,          "Nieuw",                             "New") \
  X(Y_SENT,         "Verstuurd via de seriele poort.",   "Sent over the serial port.") \
  X(Y_MAKING,       "Sleutel maken...",                  "Making a key...") \
  X(Y_WAIT,         "Even geduld",                       "One moment") \
  X(Y_MADE,         "Nieuwe sleutel gemaakt en opgeslagen.", "New key made and saved.") \
  X(Y_FAILED,       "Mislukt: oude sleutel behouden.",   "Failed: old key kept.") \
  X(N_TITLE,        "Nieuwe sleutel maken?",             "Make a new key?") \
  X(N_1,            "Het board maakt een nieuw ed25519-", "The board makes a new ed25519 key") \
  X(N_2,            "sleutelpaar. De huidige sleutel is", "pair. The current key is gone after") \
  X(N_3,            "daarna weg: servers die alleen de",  "that: servers that only know the") \
  X(N_4,            "oude kennen, laten je niet meer in.", "old one will no longer let you in.") \
  X(N_5,            "De huidige verbinding blijft open.", "The current connection stays open.") \
  X(N_6,            "Zet de nieuwe publieke sleutel in",  "Put the new public key in") \
  X(N_7,            "~/.ssh/authorized_keys op de server.", "~/.ssh/authorized_keys on the server.") \
  X(N_MAKE,         "Maak nieuwe",                       "Make new") \
  /* keyboard */ \
  X(KB_SPACE,       "spatie",                            "space") \
  /* themes, in Theme order */ \
  X(TH_0,           "Kleur",                             "Colour") \
  X(TH_1,           "Amber",                             "Amber") \
  X(TH_2,           "Groen",                             "Green") \
  X(TH_3,           "Wit",                               "White") \
  X(TH_4,           "Rood",                              "Red") \
  X(TH_5,           "Blauw",                             "Blue")

enum Str : uint8_t {
#define X(id, nl, en) S_##id,
  STRINGS(X)
#undef X
  S_COUNT
};

const char *const STR_NL[S_COUNT] = {
#define X(id, nl, en) nl,
  STRINGS(X)
#undef X
};
const char *const STR_EN[S_COUNT] = {
#define X(id, nl, en) en,
  STRINGS(X)
#undef X
};

enum Lang : uint8_t { LANG_NL, LANG_EN, NLANGS };
const char *const langCodes[NLANGS] = {"NL", "EN"};
uint8_t lang = LANG_NL;

const char *const *const STRS[NLANGS] = {STR_NL, STR_EN};

inline const char *T(Str s) { return STRS[lang][s]; }
inline const char *themeName(int t) { return T(Str(S_TH_0 + t)); }

// formatted text in the current language
String tr(int s, ...) {
  char b[160];
  va_list ap; va_start(ap, s);
  vsnprintf(b, sizeof(b), T(Str(s)), ap);
  va_end(ap);
  return String(b);
}
