# SSH terminal for the Cheap Yellow Display

> **Note:** this project, including its code, tools and documentation, was written by an
> AI coding assistant, directed and tested on real hardware by a human.

A small stand-alone SSH terminal on the **ESP32-2432S024R**, the 2.4" "Cheap Yellow Display"
with resistive touch. It joins your Wi-Fi, logs in with its own ed25519 key and runs a
command or a login shell. It was made to run [RevBank](https://codeberg.org/revspace/revbank),
the bar tab system of hackerspace RevSpace, at a table.

| Colour (Tango) | Amber | Green | White |
|---|---|---|---|
| ![](docs/terminal-kleur.png) | ![](docs/terminal-amber.png) | ![](docs/terminal-groen.png) | ![](docs/terminal-wit.png) |

*RevBank's help screen, taken from the board over serial.*

## Features

- **VT100/xterm emulation**: colours (16, 256 and true colour), bold, reverse video,
  scrolling regions, application cursor keys, DEC line drawing. The alternate screen is
  cleared on switching, not saved and restored.
  The pty is resized when you change the font, so full-screen programs fit.
- **Full character set**: CP437 glyphs plus the euro sign, and box drawing and block
  elements drawn per pixel, so QR codes made of half blocks scan.
- **Seven fonts**, from 4x6 (80x38) to VGA 8x16 (40x14).
- **Six themes**: full colour, or phosphor-style amber, green, white, red or blue.
  The colour theme has four palettes: VGA, xterm, Tango and Solarized.
- **Status bar**: connection, connected time and Wi-Fi signal strength.
- **Dutch or English** user interface, switched with the globe button in the settings menu.
- **Settings menu** behind the **BOOT** button: display, Wi-Fi (with a network scan),
  SSH (host, user, command, pinned host key, the board's own name) and the key.
  Text is entered with an on-screen keyboard. Everything is kept in flash.
- **Own SSH key**: the menu shows the public key as a QR code and as text, sends it over
  the serial port, and can make a new ed25519 key pair on the board.
- **Host key pinning**: trust on first use, then the server's ed25519 key must match.
- **RGB LED** that breathes softly in the theme colour while the session is up (can be off).
- **Keyboard over USB serial**: type on your computer and it goes to the SSH session.
  Enter sends CR; arrow keys follow the server's cursor key mode.

![Display settings](docs/menu-display.png)

## Hardware

Only for the **ESP32-2432S024R** (2.4", resistive touch, ILI9341 IPS panel).
Code for the common 2.8" ESP32-2432S028R gives a black screen on this board, and the
reverse is also true: pins, backlight (GPIO27) and colour inversion differ.
The touch controller shares the SPI bus with the display and is read through TFT_eSPI.

## Building

PlatformIO with the Arduino framework (core 3.x). Libraries: TFT_eSPI and LibSSH-ESP32.

1. Make a key pair for the board, and put the public half in `~/.ssh/authorized_keys`
   on the server:
   ```sh
   mkdir -p keys && ssh-keygen -t ed25519 -N "" -C cyd-sshterm -f keys/cyd_ed25519
   ```
2. Write `src/secrets.h` (the Wi-Fi password is asked for, not passed on the command line):
   ```sh
   ./make_secrets.sh <wifi-ssid> <ssh-host> <ssh-user> [host-key-sha256] [command]
   ```
   These are only the defaults for the first boot; after that the menu and flash take over.
   An empty host key fingerprint means trust on first use.
3. Build and flash: `pio run -t upload`.

`src/secrets.h` and `keys/` are in `.gitignore`.

## Tools

- `tools/monitor.py` (or `monitor.sh`): serial terminal that does **not** reset the board
  when it opens the port (it drops RTS before DTR), passes Ctrl+C through and exits with Ctrl+].
- `tools/shot.py`: screenshot over serial, plus remote control for testing:
  `shot.py out.png m t:160,120 w:2 k:help\r` (BOOT button, tap, wait, type).
  It corrects this panel's read-back, which arrives one byte late.
- `tools/mkfonts.py`: builds `src/fonts.h` from X11 misc-fixed and the Linux console VGA fonts.
- `tools/mkicons.py`: draws the menu icons and writes `src/icons.h` (4-bit anti-aliased).

All user interface texts are in `src/lang.h`, one line per text with the Dutch and the
English version side by side. Another language needs one more column there and an entry in the
language list at the bottom of that file.

## Table stand

`stand/` has a 3D-printable stand (OpenSCAD with parameters, and STL files). The board
hangs on four pins through its mounting holes (67.8 × 36.5 mm centre to centre) and leans
back 20°. The back stays open for the BOOT button, and the bottom edge stays clear for the
connectors. Print `pastest.stl` first to check the hole spacing; no supports are needed.

![Stand](docs/stand.png)

## Credits

- Fonts: X11 misc-fixed (public domain), the Linux console Uni2-VGA fonts, and the GLCD
  font that comes with TFT_eSPI.
- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) by Bodmer,
  [LibSSH-ESP32](https://github.com/ewpa/LibSSH-ESP32) by Ewan Parker (libssh, LGPL),
  and the QR code generator in ESP-IDF.

## License

MIT, see [LICENSE](LICENSE).
