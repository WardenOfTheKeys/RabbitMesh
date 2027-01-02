#!/usr/bin/env python3
"""The M9's center button arrives as Enter. A page that takes every key itself (wantsAllKeys) gets it
in key(), not press(), so Enter there has to do what a press does, or the button does nothing (the
repeater console's list of commands didn't open on an M9 in 0.3.8)."""
import glob, os, re, sys
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")

def braces(text, at):                     # the block that opens at or after `at`
    i = text.index("{", at); depth = 0
    for j in range(i, len(text)):
        depth += (text[j] == "{") - (text[j] == "}")
        if not depth: return text[i + 1:j]
    return text[i + 1:]

classes, whole = {}, ""
for path in sorted(glob.glob(os.path.join(root, "*.cpp")) + glob.glob(os.path.join(root, "*.h"))):
    text = re.sub(r"'[{}]'", "' '", open(path, encoding="utf-8").read())
    whole += text
    for m in re.finditer(r"^class (\w+)(?: final)?\s*:\s*public (\w+)[^;{]*\{", text, re.M):
        classes[m[1]] = (os.path.basename(path), m[2], braces(text, m.start()))

def method(name, sig):                    # its body, its own or inherited
    while name in classes:
        _, base, body = classes[name]
        m = re.search(sig + r"\s*(?:override)?\s*(\{|;)", body)
        if m and m[1] == "{": return braces(body, m.end() - 1)
        if m:
            d = re.search(r"void " + name + "::" + sig.replace("void ", "", 1), whole)
            return braces(whole, d.start()) if d else ""
        name = base
    return None

# Looked at by hand: in Blocks the center drops (a T-Deck click turns); Sudoku calls the same pencil().
FINE = {"BlocksView", "SudokuView"}
bad, seen = [], 0
bases = {c[1] for c in classes.values()}
for name, (path, _, body) in classes.items():
    if not re.search(r"true", method(name, r"bool wantsAllKeys\(\)") or ""): continue
    if name in bases and "= 0;" in body: continue                 # never shown itself
    seen += 1
    key, press = method(name, r"void key\(char(?: \w+)?\)"), method(name, r"void press\(\)") or ""
    does = {"press"} | ({re.sub(r"\(.*", "", press.strip())} if press.count(";") == 1 else set())
    after = key.split(r"'\n'", 1)[1][:120] if key and r"'\n'" in key else key if key and key.count(";") == 1 else ""
    if name not in FINE and not any(d + "(" in after for d in does): bad.append(f"{path}: {name}")
for b in bad: print("the M9's center button may do nothing on", b)
if seen < 15: bad.append(""); print("only", seen, "pages found: has the code's shape changed?")
print(f"center button: {seen} pages,", "FAILED" if bad else "all ok")
sys.exit(bool(bad))
