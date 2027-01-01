#!/usr/bin/env python3
"""Add emoji to src/emoji_data.h, drawn from Google's Noto Color Emoji (SIL Open Font License 1.1).

Usage: python3 tools/add_emoji.py /path/to/NotoColorEmoji.ttf "🥕🐇📻" …
Those already there are left as they are. Made of several characters: give it a private code point,
"E001=🏳️‍🌈" (sanitize() and the picker in src/ know the two there are). "-1F1F1" takes one out. Text in messages names an emoji by its place in the
table with one byte and a marker (src/ui.cpp, sanitize), so there can be 508 at most.
Needs Pillow."""
import re, sys
from PIL import Image, ImageDraw, ImageFont

HEADER = "src/emoji_data.h"
font = ImageFont.truetype(sys.argv[1], 109)          # the size its pictures are stored at

def draw(ch):
    big = Image.new("RGBA", (160, 160), (0, 0, 0, 0))
    ImageDraw.Draw(big).text((12, 16), ch, font=font, embedded_color=True)
    box = big.getbbox()
    if not box:
        raise SystemExit(f"{ch} isn't in this font")
    big = big.crop(box)
    side = max(big.size)
    square = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    square.paste(big, ((side - big.width) // 2, (side - big.height) // 2))
    small = square.convert("RGBa").resize((16, 16), Image.BOX if side % 16 == 0 else Image.LANCZOS).convert("RGBA")
    out = []
    for r, g, b, a in small.get_flattened_data() if hasattr(small, "get_flattened_data") else small.getdata():
        c = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3 if a else 0
        out += [c & 255, c >> 8, a]
    return out

s = open(HEADER, encoding="utf-8").read()
cps = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]+)", re.search(r"EMOJI_CP\[EMOJI_COUNT\] = \{(.*?)\};", s, re.S)[1])]
at = s.index("EMOJI_PIX[EMOJI_COUNT]")
rows = re.findall(r"\{([0-9xA-Fa-f,\s]+)\}", s[s.index("{", s.index("=", at)) + 1:])
assert len(rows) == len(cps), (len(rows), len(cps))
table = {c: r for c, r in zip(cps, rows)}
new = []
for word in sys.argv[2:]:
    if word.startswith("-"):
        table.pop(int(word[1:], 16), None)
        continue
    code, _, seq = word.partition("=")
    for cp, ch in [(int(code, 16), seq)] if seq else [(ord(c), c) for c in word]:
        # No modifiers, and none twice.
        if cp in table or 0xFE00 <= cp <= 0xFE0F or 0x1F3FB <= cp <= 0x1F3FF:
            continue
        table[cp] = ",".join(str(v) for v in draw(ch))
        new.append(ch)
assert len(table) <= 508, "no room for more"
order = sorted(table)
head = re.sub(r"^// \d+ colour emoji", f"// {len(order)} colour emoji", s[:s.index("static const uint16_t EMOJI_COUNT")])
decl = s[at - 60:s.index("{", s.index("=", at)) + 1]
decl = decl[decl.index("static const"):]
with open(HEADER, "w", encoding="utf-8") as f:
    f.write(head + f"static const uint16_t EMOJI_COUNT = {len(order)};\nstatic const uint32_t EMOJI_CP[EMOJI_COUNT] = {{\n")
    f.write(",".join(f"0x{c:X}" for c in order) + "\n};\n" + decl + "\n")
    f.write(",\n".join("{" + table[c].strip() + "}" for c in order) + "\n};\n")
print(f"added {len(new)}: {''.join(new)}; {len(order)} in all")
