#!/usr/bin/env python3
"""Screenshot / remote control of the SSH terminal over serial (test hook, Ctrl+\\ commands).
Usage: shot.py out.png [action ...]   actions: m (BOOT button), t:X,Y (tap), w:SEC (wait), k:TEXT (type, \\r = Enter)"""
import sys, time, serial, glob, os
from PIL import Image
port = "/dev/serial/by-id/usb-1a86_USB_Serial-if00-port0"
if not os.path.exists(port): port = (sorted(glob.glob("/dev/ttyUSB*")) or sys.exit("geen /dev/ttyUSB*"))[0]
s = serial.Serial(port, 115200, timeout=5)   # opens with DTR and RTS both on: no reset
s.rts = False; s.dtr = False                  # RTS off before DTR, or the board resets (see monitor.py)
time.sleep(0.3)
for a in sys.argv[2:]:
    if a == "m": s.write(b"\x1cm")
    elif a.startswith("t:"): x, y = map(int, a[2:].split(",")); s.write(b"\x1ct%03d%03d" % (x, y))
    elif a.startswith("w:"): time.sleep(float(a[2:])); continue
    elif a.startswith("k:"): s.write(a[2:].encode().decode("unicode_escape").encode())
    time.sleep(1.2)
s.reset_input_buffer(); s.write(b"\x1cs")
while True:
    line = s.readline()
    if not line: sys.exit("geen antwoord")
    if line.startswith(b"SHOT"): break
raw = []
while len(raw) < 320 * 240:
    rec = s.read(3)
    if len(rec) < 3: sys.exit(f"afgebroken na {len(raw)} pixels")
    raw += [(rec[1] << 8) | rec[2]] * rec[0]
# The panel's read-back on this board is one byte late: what reads as (R, G, B) is really
# (B of the previous pixel, R, G). Shift it back (within each line, as read per line).
img = Image.new("RGB", (320, 240)); px = img.load()
for y in range(240):
    for x in range(320):
        v = raw[y * 320 + x]
        nxt = raw[y * 320 + x + 1] if x < 319 else 0
        px[x, y] = (((v >> 5) & 63) << 2, (v & 31) << 3, ((nxt >> 11) & 31) << 3)
img.resize((640, 480), Image.NEAREST).save(sys.argv[1])
print("ok", sys.argv[1])
