#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Lil Nessy's pictures, all of them type: the maker's mark (assets/encanti-e.jpg) turned into characters at the
size of the switch-on screen, and a small picture for each factory sound. No letters and no digits: marks only.
   python3 tools/gen_pk_art.py > firmware/src/pk_art.h         (needs Pillow and numpy)
The mark is matched cell by cell: each 8 x 16 cell of the scaled picture gets the mark whose shape, in the firmware's
own font, is nearest to it."""
import re, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
MARKS = " .,:;'\"`^~-_=+*#%@/\\|()[]{}<>!"


def font_s():
    """the firmware's small font as {char: 16 x 8 array of 0..1}"""
    src = (ROOT / "firmware/gen/felucca_font.h").read_text()

    def arr(name):
        body = re.search(name + r"\[\d*\] = \{(.*?)\};", src, re.S).group(1)
        return [int(x, 0) for x in re.findall(r"0x[0-9a-fA-F]+|\d+", body)]
    data, bw, off = arr("FONT_S_DATA"), arr("FONT_S_BW"), arr("FONT_S_OFF")
    out = {}
    for i in range(95):
        w, bpr = bw[i], (bw[i] + 1) // 2
        g = np.zeros((16, w))
        for y in range(16):
            for x in range(w):
                v = data[off[i] + y * bpr + x // 2]
                g[y, x] = ((v & 15) if x & 1 else (v >> 4)) / 15.0
        out[chr(32 + i)] = g[:, 2:10]
    return out


def to_marks(img, cols, rows, font, gain=1.0):
    """a grey picture (white on black) as rows of marks"""
    im = img.resize((cols * 8, rows * 16), Image.LANCZOS)
    a = np.asarray(im, dtype=float) / 255.0
    blur = lambda g: np.asarray(Image.fromarray((g * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.6)), dtype=float) / 255.0
    ab = blur(a)
    gl = {c: blur(font[c]) for c in MARKS}
    lines = []
    for r in range(rows):
        line = ""
        for c in range(cols):
            cell = ab[r * 16:(r + 1) * 16, c * 8:(c + 1) * 8] * gain
            best, bd = " ", 1e9
            for ch, g in gl.items():
                d = ((cell * 0.42 - g) ** 2).sum()      # (a mark is thin: a full white cell is about a '#')
                if d < bd:
                    best, bd = ch, d
            line += best
        lines.append(line)
    return lines


def emblem(size, ring):
    """the mark, made plain for so few cells: the picture's letter (everything inside its fine rings) and one
    ring drawn round it in place of the three, `ring` its width as a part of the size"""
    from PIL import ImageDraw
    src = Image.open(ROOT / "assets/encanti-e.jpg").convert("L")
    w, h = src.size
    cx, cy, keep = w / 2.0, h / 2.0 + 1, 0.345 * w          # the letter and what sits on it lie within this radius
    yy, xx = np.mgrid[0:h, 0:w]
    a = np.asarray(src, dtype=float)
    a[(xx - cx) ** 2 + (yy - cy) ** 2 > keep ** 2] = 0
    crop = Image.fromarray(a.astype(np.uint8)).crop((int(cx - keep), int(cy - keep), int(cx + keep), int(cy + keep)))
    out = Image.new("L", (size, size), 0)
    inner = int(size * 0.80)
    out.paste(crop.resize((inner, inner), Image.LANCZOS), ((size - inner) // 2, (size - inner) // 2))
    d = ImageDraw.Draw(out)
    m = size * 0.025
    d.ellipse((m, m, size - m, size - m), outline=255, width=max(2, int(size * ring)))
    return out


# one picture a sound, 9 x 3, in the order of pk_presets.h
ICONS = r"""
NYLON
 .-.     
( * )===:
 `-'     
STEEL
 .-.     
( @ )===#
 `-'     
MUTED
 .-. _   
( * )=)=:
 `-'     
JAZZBOX
 .--.    
( {} )==:
 `--'    
TWANGER
 __.     
[ ::>===+
 ~~'     
HARP
 /|      
/ |\     
~~|~|\   
KOTO
_________
^-^-^-^-^
=========
BANJO
 _       
(#)=====:
 ~       
OUD
 .-.    /
(:::)==' 
 `-'     
MANDOLIN
 .-.     
<:*:>==+ 
 `-'     
UKULELE
 ._.     
(.*.)==: 
 `~'     
TWELVE
 .-. ====
( * )===:
 `-'     
UPRIGHT
 .--.    
( () )==@
 `--'  ' 
PBASS
 __.     
[ ##>==::
 ~~'     
SLAP
 __. !   
[ ##>==::
 ~~'     
FRETLESS
 __.     
[ ##>~~::
 ~~'     
SUBWIRE
|       |
|~~~~~~~|
|       |
CLAV
_________
|||||||||
[#|#|#|#]
DULCIMER
 /-----\ 
/=======\
 !     ! 
FELT
---------
   (_)   
    |    
QUILL
---------
   <|    
    |    
CIMBALOM
 _______ 
/=#=#=#=\
 \  !  / 
MUSICBOX
 .:.:.   
(.:.:.)  
 |||||   
TINE
=======  
   |     
---*     
KALIMBA
 ||!||   
[|||||]  
[__*__]  
SITAR
 _   ' ' 
(@)=====-
 ~  ' '  
TANPURA
 .-.     
(   )====
 `-'     
SHAMISEN
 __      
[##]----'
 ~~      
GUZHENG
.-------.
/^/^/^/^/
`======='
BERIMBAU
  .-~-.  
 /     \ 
(*)-----'
SAZ
 .-.     
<:::>====
 `-'     
BOWED
 .^.  /  
( : )/== 
 `-'/    
CELLO
 .^.  /  
({ })/===
 `-'/ |  
SCRAPER
 ' , ' , 
~~~~~~~~~
  %%%    
EBOW
  [=]    
  )|(    
---------
GLASSBOW
 \___/   
  \_/  / 
   | _/  
WINDHARP
~ ~ |||||
 ~ ~|||||
~ ~ |||||
TREMOLO
 <*> <*> 
---------
         
RATCHET
 .^-^.   
< (*) >--
 `-'-'   
SWELLS
     _.-'
 _.-'    
'-._____ 
PULSAR
 _   _   
| | | | |
  |_| |_|
DICEPICK
 .---.   
 |: :|   
 '---'   
BUZZSAW
 /|/|/|/|
/ / / / /
~~~~~~~~~
HEARTBEAT
     ^   
__/\/ \ _
       ' 
DIVEBOMB
'-.      
   '-.   
      '>*
WHALE
  .---.  
>(  '  ) 
  `~~~'^ 
PYLON
   /\    
--/##\---
 /_||_\  
RUBBER
 .-----. 
<       >
 `-----' 
"""
USER_ICON = ["  . ' .  ", ".  ( )  .", "  ' . '  "]


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    font = font_s()
    names = re.findall(r'\{"([A-Z0-9 ]+)",\s+\{', (ROOT / "firmware/src/pk_presets.h").read_text())
    blocks = [b for b in ICONS.strip("\n").split("\n")]
    icons = {}
    for i in range(0, len(blocks), 4):
        rows = [(r + " " * 9)[:9] for r in blocks[i + 1:i + 4]]
        icons[blocks[i].strip()] = rows
    for n in names:
        if n not in icons:
            sys.exit(f"gen_pk_art: no picture for {n}")
        for r in icons[n]:
            if re.search(r"[A-Za-z0-9]", r):
                sys.exit(f"gen_pk_art: a letter or a digit in {n}'s picture")
    big = to_marks(emblem(1040, 0.036), 26, 13, font)        # the load screen: 208 x 208
    print("/* SPDX-License-Identifier: GPL-3.0-only */")
    print("/* generated by tools/gen_pk_art.py: do not edit. The mark is Encanti's (assets/encanti-e.jpg). */")
    print("#pragma once")
    print("#define PK_LOGO_W 26u\n#define PK_LOGO_H 13u")
    print("static const char *const PK_LOGO[PK_LOGO_H] = {\n" + "\n".join("    " + cstr(l) + "," for l in big) + "\n};")
    print("#define PK_ICON_W 9u\n#define PK_ICON_H 3u")
    print("static const char *const PK_ICON[][PK_ICON_H] = {")
    for n in names:
        print("    {" + ", ".join(cstr(r) for r in icons[n]) + "},   /* " + n + " */")
    print("    {" + ", ".join(cstr(r) for r in USER_ICON) + "},   /* the user's sounds */")
    print("};")


main()
