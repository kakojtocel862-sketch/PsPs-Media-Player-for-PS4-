#!/usr/bin/env python3
"""Generate runtime assets for PsPs Player (run on a PC, output goes to assets/ and sce_sys/).

  assets/splash.raw    1920x1080 BGRA8 (what the PS4 framebuffer expects)
  assets/font_32.bin   glyph atlas, DejaVu Sans, Latin + Cyrillic
  assets/font_56.bin
  sce_sys/param.sfo
"""
import struct, sys
from pathlib import Path
from PIL import Image, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
if len(sys.argv) > 1:
    FONT = sys.argv[1]

def splash():
    im = Image.open(ROOT / "sce_sys" / "pic1.png").convert("RGBA").resize((1920, 1080))
    r, g, b, a = im.split()
    (ROOT / "assets" / "splash.raw").write_bytes(Image.merge("RGBA", (b, g, r, a)).tobytes())

def codepoints():
    cps = list(range(0x20, 0x7F)) + list(range(0x400, 0x460)) + [0xAB, 0xBB, 0x2014, 0x2013, 0x2022, 0x2026, 0x2605, 0x25B6, 0x2715, 0x2191, 0x2193, 0x2190, 0x2192, 0x25CB]
    return sorted(set(cps))  # the C loader binary-searches this table

def font(size):
    f = ImageFont.truetype(FONT, size)
    asc, desc = f.getmetrics()
    glyphs, blob = [], bytearray()
    for cp in codepoints():
        ch = chr(cp)
        if cp not in (0x20,) and f.getmask(ch).getbbox() is None:
            continue  # font has no glyph
        adv = int(round(f.getlength(ch)))
        l, t, r, b = f.getbbox(ch, anchor="ls")  # relative to baseline origin
        w, h = max(r - l, 0), max(b - t, 0)
        data = b""
        if w and h:
            m = Image.new("L", (w, h), 0)
            from PIL import ImageDraw
            ImageDraw.Draw(m).text((-l, -t), ch, font=f, fill=255, anchor="ls")
            data = m.tobytes()
        glyphs.append((cp, w, h, l, t, adv, len(blob)))
        blob += data
    header = b"PFNT" + struct.pack("<IIII", len(glyphs), asc + desc, asc, 0)
    table = b"".join(struct.pack("<IHHhhhHI", cp, w, h, l, t, adv, 0, off) for cp, w, h, l, t, adv, off in glyphs)
    (ROOT / "assets" / f"font_{size}.bin").write_bytes(header + table + bytes(blob))
    print(f"font_{size}.bin: {len(glyphs)} glyphs, {len(blob)} bytes of alpha")

def sfo(entries):
    """entries: dict key -> str | int. Written sorted by key, as the PS4 expects."""
    keys = sorted(entries)
    ktab, dtab, idx = b"", b"", []
    for k in keys:
        v = entries[k]
        koff = len(ktab); ktab += k.encode() + b"\0"
        if isinstance(v, int):
            fmt, data, ln, mx = 0x0404, struct.pack("<I", v), 4, 4
        else:
            raw = v.encode() + b"\0"
            mx = {"TITLE": 128, "TITLE_ID": 12, "CONTENT_ID": 48,
                  "APP_VER": 8, "VERSION": 8, "CATEGORY": 4, "FORMAT": 4}.get(k, max(len(raw), 8))
            fmt, data, ln = 0x0204, raw + b"\0" * (mx - len(raw)), len(raw)
        idx.append((koff, fmt, ln, mx, len(dtab))); dtab += data
    while len(ktab) % 4: ktab += b"\0"
    n = len(keys)
    kt_off = 20 + 16 * n
    dt_off = kt_off + len(ktab)
    out = struct.pack("<4sIIII", b"\0PSF", 0x101, kt_off, dt_off, n)
    for koff, fmt, ln, mx, doff in idx:
        out += struct.pack("<HHIII", koff, fmt, ln, mx, doff)
    return out + ktab + dtab

def param_sfo():
    (ROOT / "sce_sys" / "param.sfo").write_bytes(sfo({
        "APP_TYPE": 1, "APP_VER": "01.00", "ATTRIBUTE": 0, "CATEGORY": "gd",
        "CONTENT_ID": "IV0000-PSPS00001_00-PSPSPLAYER000000",
        "DOWNLOAD_DATA_SIZE": 0, "FORMAT": "obs", "PARENTAL_LEVEL": 1,
        "SYSTEM_VER": 0, "TITLE": "PsPs Player", "TITLE_ID": "PSPS00001", "VERSION": "01.00",
    }))

if __name__ == "__main__":
    (ROOT / "assets").mkdir(exist_ok=True)
    splash(); font(32); font(56); param_sfo()
    print("ok")
