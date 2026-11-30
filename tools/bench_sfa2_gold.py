"""Benchmark Street Fighter Alpha 2 Gold (PS1, SLUS_005.84) Zangief vs Gen load & 60 FPS."""
import sys, os
import numpy as np
sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "common")))
from emu import E

cue = sys.argv[1] if len(sys.argv) > 1 else r"C:\projects\sfa2-ps1\work\sfc2\sfc2.cue"
tag = sys.argv[2] if len(sys.argv) > 2 else "gold_stock"
p1_char = sys.argv[3] if len(sys.argv) > 3 else "zangief"
p2_char = sys.argv[4] if len(sys.argv) > 4 else "gen"

def bf(e: E) -> float:
    return float((np.array(e.image()).sum(axis=2) > 30).mean())

e = E(cue=cue)
e.step(2200)
# Skip intro to reach Title Screen (~f=3180)
for _ in range(8):
    e.tap("start", 6, 45)
e.step(640)
e.tap("cross", 6, 120)  # Title -> Mode Select (takes ~100f to fade in)
e.tap("cross", 6, 60)   # ensure Mode Select active if first tap skipped title flash
e.shot(f"{tag}_01_menu")
e.tap("down", 6, 25)    # highlight VERSUS MODE
e.tap("cross", 6, 540)  # enter VERSUS MODE -> Player Select
e.shot(f"{tag}_02_charsel")

def pick(port, char):
    if port == 0:
        moves = {
            "ryu": [],
            "zangief": ["down", "right", "right", "right", "right"],
            "sakura":  ["down", "right", "right"],
            "gen":     ["down", "right"],
        }[char]
    else:
        moves = {
            "ken": [],
            "gen":     ["down", "left", "left", "left"],
            "sakura":  ["down", "left", "left"],
            "zangief": ["down"],
        }[char]
    for m in moves:
        e.tap(m, 4, 15, port=port)
    e.tap("cross", 4, 25, port=port)

pick(0, p1_char)
pick(1, p2_char)
e.step(30)
e.tap("cross", 4, 10)  # confirm stage/speed if prompted
e.tap("start", 4, 10)

# Measure exact load time from Start press until live battle stage renders!
f_start = e.f
saw_dark = False
load_f = None
for s in range(1, 1800):
    e.step(1)
    if s % 4 == 0:
        nb = bf(e)
        if not saw_dark and nb < 0.20:
            saw_dark = True
        elif saw_dark and nb > 0.55:
            load_f = e.f - f_start
            break

e.step(240)
shot_start = e.shot(f"{tag}_start")

btns1 = ["right+square", "right+triangle", "circle", "up+right+cross", "left+square", "down+circle"]
btns2 = ["left+square", "left+triangle", "circle", "up+left+cross", "right+square", "down+circle"]
prev = np.array(e.image())
changed = 0
for f in range(300):
    b1 = btns1[(f // 12) % len(btns1)] if (f % 12) < 5 else ""
    b2 = btns2[(f // 12) % len(btns2)] if (f % 12) < 5 else ""
    e.step(1, b1, b2)
    cur = np.array(e.image())
    if not np.array_equal(cur, prev):
        changed += 1
        prev = cur

shot = e.shot(f"{tag}_combat")
ls = f"{load_f/60.0:.2f}s" if load_f is not None else "N/A"
print(f"[{tag}] SFA2 Gold ({p1_char} vs {p2_char}): load={load_f}f ({ls}) | unique={changed}/300 | start={shot_start} | combat={shot}")
