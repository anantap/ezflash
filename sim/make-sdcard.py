#!/usr/bin/env python3
"""Makes the fake SD card for the emulator preview.

A FAT32 image with folders, ROM files of realistic sizes (only a header,
the rest zeros), box art and a "recently played" list. Written to the
preview ROM as a sparse image: only sectors that aren't all zeros are kept.
Needs mkfs.fat (dosfstools), mtools and Pillow.
    sim/make-sdcard.py out/sdcard.bin
"""
import os, struct, subprocess, sys, tempfile
from PIL import Image, ImageDraw

MB = 1 << 20
# (folder, file name, header title, game code, size in MB, box art colors or None)
GAMES = [
    ("", "Astro Courier.gba",            "ASTROCOURIER", "AACE", 16, ((255, 120, 60), (60, 20, 90))),
    ("", "Beetle Kart Advance.gba",      "BEETLEKART",   "ABKE", 8,  ((80, 200, 120), (10, 60, 70))),
    ("", "Castle of Hollow Stars.gba",   "HOLLOWSTARS",  "ACHE", 32, ((150, 110, 255), (20, 10, 40))),
    ("", "Deep Reef Diver.gba",          "REEFDIVER",    "ADRE", 8,  ((40, 180, 255), (5, 30, 80))),
    ("", "Ember Knight Chronicles.gba",  "EMBERKNIGHT",  "AEKE", 16, ((255, 80, 80), (40, 10, 10))),
    ("", "Fox and the Lantern Fields.gba","FOXLANTERN",  "AFLE", 8,  None),
    ("", "Gearwork Tactics.gba",         "GEARWORK",     "AGTE", 16, ((230, 190, 90), (50, 40, 20))),
    ("", "Harbor Town Story.gba",        "HARBORTOWN",   "AHTE", 16, ((255, 170, 200), (60, 30, 60))),
    ("", "Iron Owl Squadron.gba",        "IRONOWL",      "AIOE", 4,  None),
    ("", "Jumpstart Rally.gba",          "JUMPSTART",    "AJRE", 8,  ((255, 220, 0), (90, 30, 0))),
    ("", "Kitsune Moon Quest.gba",       "KITSUNEMOON",  "AKME", 32, ((255, 140, 30), (20, 20, 60))),
    ("", "Lumen Puzzle Garden.gba",      "LUMENPUZZLE",  "ALPE", 4,  ((120, 255, 200), (20, 60, 50))),
    ("", "Mecha Pilot Zero.gba",         "MECHAZERO",    "AMZE", 16, None),
    ("", "Nightfall Racing.gba",         "NIGHTFALL",    "ANRE", 8,  ((90, 90, 255), (0, 0, 30))),
    ("Homebrew", "Pixel Garden Demo.gba",    "PIXELGARDEN",  "BPGE", 1, None),
    ("Homebrew", "Starfield Shooter.gba",    "STARFIELD",    "BSSE", 2, None),
    ("Homebrew", "Starfield Shooter Deluxe Edition with Extra Levels (Rev 2).gba", "STARFIELDDX", "BSDE", 2, None),
    ("Homebrew", "Tiny Tower Builder.gba",   "TINYTOWER",    "BTTE", 1, None),
    ("Homebrew/Jam entries", "Moss Golem.gba",    "MOSSGOLEM",  "BMGE", 1, None),
    ("Homebrew/Jam entries", "Paper Comet.gba",   "PAPERCOMET", "BPCE", 1, None),
    ("GB", "Pocket Farm.gbc",              None, None, 1, None),
    ("GB", "Retro Runner.gb",              None, None, 1, None),
    ("NES", "Cloud Hopper.nes",            None, None, 1, None),
    ("NES", "Dungeon Bell.nes",            None, None, 1, None),
    ("A Folder With A Very Long Name For Testing How Titles Are Cut", "The Legend of the Extraordinarily Long Game Name That Never Ends (Europe) (En,Fr,De,Es,It).gba", None, None, 1, None),
]
FOLDERS = ["Favorites", "Homebrew", "Homebrew/Jam entries", "GB", "NES", "SAVER", "IMGS", "Empty",
           "A Folder With A Very Long Name For Testing How Titles Are Cut"]
RECENT = ["/Kitsune Moon Quest.gba", "/Astro Courier.gba", "/Harbor Town Story.gba",
          "/Homebrew/Starfield Shooter.gba", "/Beetle Kart Advance.gba"]

def rom(path, title, code, size_mb):
    h = bytearray(0xC0)
    h[0:4] = b"\x2e\x00\x00\xea"
    h[0xA0:0xAC] = title.encode().ljust(12, b"\0")
    h[0xAC:0xB0] = code.encode()
    h[0xB0:0xB2] = b"01"
    h[0xB2] = 0x96
    h[0xBD] = (-(sum(h[0xA0:0xBD]) + 0x19)) & 0xFF
    with open(path, "wb") as f:
        f.write(h)
        f.truncate(size_mb * MB)

# the PSP launcher's invented scenes, for some of the games
SCENES = {"Kitsune Moon Quest": "Fox & Lantern", "Beetle Kart Advance": "Dust Rally",
          "Nightfall Racing": "Night Tram", "Deep Reef Diver": "Tide Breaker",
          "Harbor Town Story": "Tide Breaker", "Castle of Hollow Stars": "Echo Valley",
          "Astro Courier": "Night Tram"}
_scene_cache = {}
def scene(title):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import art_scenes
    name = SCENES[title]
    if name not in _scene_cache:
        im = art_scenes.done(art_scenes.A[name]()).convert("RGB")
        w = im.height * 3 // 2                          # 3:2, from the middle
        im = im.crop(((im.width - w) // 2, 0, (im.width - w) // 2 + w, im.height))
        _scene_cache[name] = im.resize((120, 80), Image.LANCZOS)
    return _scene_cache[name]

def boxart(path, top, bottom, title):
    """120x80 placeholder art in the kernel's format: 54-byte BMP header, then
    BGR555 rows top to bottom, as the kernel draws them straight to the screen."""
    w, h = 120, 80
    if title in SCENES:
        im = scene(title)
        return write_bmp(path, im)
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / (h - 1)
        d.line([(0, y), (w, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(top, bottom)))
    for i in range(6):  # a few soft shapes so it reads as a picture
        r = 10 + i * 7
        x0, y0 = 20 + i * 17, 50 - i * 5
        d.ellipse([x0 - r, y0 - r, x0 + r, y0 + r], outline=tuple(min(255, c + 40) for c in top))
    words = title.split()
    d.text((6, h - 22), " ".join(words[:2]), fill=(255, 255, 255))
    d.text((6, h - 12), " ".join(words[2:4]), fill=(255, 255, 255))
    write_bmp(path, im)

def write_bmp(path, im):
    w, h = 120, 80
    px = im.load()
    data = bytearray(54)
    data[0:2] = b"BM"
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            data += struct.pack("<H", (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10))
    open(path, "wb").write(data)

def main(out):
    size = 256 * MB
    with tempfile.TemporaryDirectory() as tmp:
        img = os.path.join(tmp, "sd.img")
        with open(img, "wb") as f:
            f.truncate(size)
        subprocess.run(["mkfs.fat", "-F", "32", "-n", "OMEGA", img], check=True, capture_output=True)
        env = dict(os.environ, MTOOLS_SKIP_CHECK="1", MTOOLS_NO_VFAT="0")
        def mt(*args):
            subprocess.run(list(args), check=True, env=env, capture_output=True)
        for d in FOLDERS:
            mt("mmd", "-i", img, "::/" + d)
        for folder, name, title, code, mb, art in GAMES:
            local = os.path.join(tmp, "rom")
            if title:
                rom(local, title, code, mb)
            else:
                with open(local, "wb") as f:
                    f.write(b"\x01")
                    f.truncate(mb * MB // 4)
            dest = "::/" + (folder + "/" if folder else "") + name
            mt("mcopy", "-i", img, local, dest)
            if art:
                for d in ("/IMGS/" + code[0], "/IMGS/%s/%s" % (code[0], code[1])):
                    subprocess.run(["mmd", "-i", img, "::" + d], env=env, capture_output=True)
                bmp = os.path.join(tmp, "art.bmp")
                boxart(bmp, art[0], art[1], name[:-4])
                mt("mcopy", "-i", img, bmp, "::/IMGS/%s/%s/%s.bmp" % (code[0], code[1], code))
        # EZ_SIM_BIG=n (sim/perf.sh): a "Library" folder of n games, written in
        # reverse order, to time reading and sorting a big folder
        big = int(os.environ.get("EZ_SIM_BIG", "0"))
        if big:
            mt("mmd", "-i", img, "::/Library")
            bd = os.path.join(tmp, "big")
            os.mkdir(bd)
            names = []
            for i in reversed(range(big)):
                n = os.path.join(bd, "Library Game %03d (Europe) (En,Fr,De).gba" % i)
                open(n, "wb").write(b"\x01")
                names.append(n)
            for k in range(0, len(names), 50):
                mt("mcopy", "-i", img, *names[k:k + 50], "::/Library/")
        # EZ_SIM_FRESH=1: a card nothing has been played from yet
        if not os.environ.get("EZ_SIM_FRESH"):
            rp = os.path.join(tmp, "recent.txt")
            open(rp, "w").write("".join(p + "\n" for p in RECENT))
            mt("mcopy", "-i", img, rp, "::/SAVER/Recently play.txt")

        # Sparse: magic, sector count, n, n sector numbers, n sectors.
        raw = open(img, "rb").read()
        idx, data = [], bytearray()
        zero = bytes(512)
        for s in range(size // 512):
            sec = raw[s * 512:(s + 1) * 512]
            if sec != zero:
                idx.append(s)
                data += sec
        blob = b"EZSIMSD\0" + struct.pack("<II", size // 512, len(idx)) + struct.pack("<%dI" % len(idx), *idx) + data
        open(out, "wb").write(blob)
        print(f"{out}: {len(idx)} sectors kept of {size // 512}, {len(blob) // 1024} KB")

if __name__ == "__main__":
    main(sys.argv[1])
