#!/usr/bin/env python3
"""Serial terminal for the CYD SSH terminal, without resetting the board.

Every key goes to the board (Ctrl+C included); Enter sends CR. Exit with Ctrl+].

Why not `pio device monitor`: opening the port makes Linux raise DTR and RTS together, which
is harmless. PlatformIO then drops DTR before RTS, and the moment with RTS on and DTR off pulls
the ESP32's EN low through the auto-reset circuit: a reset. Dropping RTS first avoids that
(tested on this board).
"""
import glob, os, select, sys, termios, tty
import serial

EXIT = b"\x1d"   # Ctrl+]

port = "/dev/serial/by-id/usb-1a86_USB_Serial-if00-port0"
if not os.path.exists(port):
    ports = sorted(glob.glob("/dev/ttyUSB*"))
    if not ports:
        sys.exit("Geen CYD-board gevonden (geen /dev/ttyUSB*)")
    port = ports[0]

s = serial.Serial(port, 115200, timeout=0)   # opens with DTR and RTS both active: no reset
s.rts = False                                # RTS off first ...
s.dtr = False                                # ... then DTR: never RTS-on-with-DTR-off

print(f"--- {port}, 115200. Afsluiten: Ctrl+]\r", flush=True)
fd = sys.stdin.fileno()
is_tty = os.isatty(fd)
old = termios.tcgetattr(fd) if is_tty else None
try:
    if is_tty:
        tty.setraw(fd)
    while True:
        r, _, _ = select.select([fd, s.fileno()], [], [])
        if s.fileno() in r:
            data = s.read(4096)
            if data:
                os.write(sys.stdout.fileno(), data)
        if fd in r:
            data = os.read(fd, 1024)
            if not data or EXIT in data:          # end of input, or Ctrl+]
                data = data.split(EXIT)[0] if data else b""
                if data:
                    s.write(data)
                break
            s.write(data)
finally:
    if is_tty:
        termios.tcsetattr(fd, termios.TCSADRAIN, old)
    s.close()                                     # closing drops DTR and RTS together: no reset
    print("\r\n--- monitor gesloten")
