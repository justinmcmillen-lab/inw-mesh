"""Build squatch-mesh-tlorapager-<version>-full.bin: the one-file image for
bmorcelli's Launcher (its LauncherHub catalog, its SD card and web installs) and for
writing at 0x0 with esptool. The web installer doesn't use it (separate parts).

Why it exists: Launcher gives every firmware whose data partition is called "spiffs"
the SAME partition. Meshtastic (LittleFS) and Squatch Mesh (SPIFFS) both call theirs
"spiffs", so each wiped the other's storage on every switch. This image declares a data
partition named "squatch" instead; Launcher creates it separately and keeps it (it
reuses a partition with the same label on later installs). The firmware mounts
"squatch" whenever it exists (main.cpp setup). Launcher only takes the first app
entry; the second (app1) is for esptool installs, so Wi-Fi updates still work there.

Launcher only gives a data partition its declared size when the image carries data for
it (an empty one gets Launcher's small default, 128-448 kB), so the partition starts
with a 16-byte marker. The firmware sees the marker on its first start, clears the
whole partition and formats it. On a reinstall over an existing "squatch" partition
the store starts fresh and comes back from the SD card and the NVS safety copy.

Layout (offsets inside this file = flash offsets, as Launcher reads them):
  0x0000    bootloader
  0x8000    partition table: nvs, otadata, app0 (ota_0), squatch (spiffs, 4 MB), app1 (ota_1)
  0x10000   app
  0x3D0000  marker (the start of the "squatch" partition), file ends after 4 kB

The app is padded to its whole 3.75 MB space (homelab fork): Launcher makes an app's slot
only as big as the app, and a later update from the pager itself needs room to grow there.
The padding is a segment with load address 0, which the bootloader skips.

usage: python tools/make_launcher_bin.py <build dir> <out-full.bin>
"""
import hashlib
import struct
import sys

APP_OFF, APP_SIZE = 0x10000, 0x3C0000
DATA_OFF, DATA_SIZE = 0x3D0000, 0x400000
MARK = b"SQUATCH-NEWSTORE"
assert len(MARK) == 16


def entry(label, ptype, subtype, off, size):
    lab = label.encode().ljust(16, b"\0")
    return struct.pack("<HBBII16sI", 0x50AA, ptype, subtype, off, size, lab, 0)


def table():
    rows = [
        entry("nvs", 1, 0x02, 0x9000, 0x5000),
        entry("otadata", 1, 0x00, 0xE000, 0x2000),
        entry("app0", 0, 0x10, APP_OFF, APP_SIZE),
        entry("squatch", 1, 0x82, DATA_OFF, DATA_SIZE),
        entry("app1", 0, 0x11, DATA_OFF + DATA_SIZE, APP_SIZE),
        entry("coredump", 1, 0x03, 0xFF0000, 0x10000),   # crash dumps, as in partitions_inw.csv
    ]
    body = b"".join(rows)
    md5 = b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(body).digest()
    return (body + md5).ljust(0xC00, b"\xff")


def pad(app, size):
    """The same app image, grown to exactly `size` bytes with a padding segment."""
    assert app[0] == 0xE9 and app[23] == 1 and size % 16 == 0, "not an app image with a hash"
    cur = 24
    for _ in range(app[1]):
        cur += 8 + struct.unpack("<I", app[cur + 4:cur + 8])[0]
    assert len(app) == (cur + 16) // 16 * 16 + 32, "unexpected image layout"
    assert app[1] < 16, "no segment left for padding"
    checksum = app[(cur + 16) // 16 * 16 - 1]
    n = (size - 32 - 16) - cur - 8                       # ends 16 before the hash; the checksum is the last of those
    if n < 4:
        return app
    n &= ~3
    out = bytearray(app[:cur]) + struct.pack("<II", 0, n) + b"\xff" * n      # an even count of ff: checksum unchanged
    out[1] += 1
    out += b"\0" * ((len(out) + 16) // 16 * 16 - 1 - len(out)) + bytes([checksum])
    out += hashlib.sha256(out).digest()
    assert len(out) == size, (len(out), size)
    return bytes(out)


def main():
    build, out = sys.argv[1], sys.argv[2]
    boot = open(build + "/bootloader.bin", "rb").read()
    app = open(build + "/firmware.bin", "rb").read()
    if len(app) > APP_SIZE:
        sys.exit(f"app is {len(app):#x} bytes, more than the {APP_SIZE:#x} slot")
    app = pad(app, APP_SIZE)
    img = bytearray(b"\xff" * (DATA_OFF + 0x1000))
    img[0:len(boot)] = boot
    img[0x8000:0x8000 + 0xC00] = table()
    img[APP_OFF:APP_OFF + len(app)] = app
    img[DATA_OFF:DATA_OFF + len(MARK)] = MARK
    open(out, "wb").write(img)
    print(f"{out}: {len(img)} bytes, app {len(app):#x}, squatch {DATA_SIZE // 1024} kB at {DATA_OFF:#x}")


if __name__ == "__main__":
    main()
