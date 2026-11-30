"""Benchmark Street Fighter Alpha 2 (PS1) load times and true 60 FPS combat."""
import sys, os
import numpy as np
sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "common")))
from emu import E

cue = sys.argv[1]
tag = sys.argv[2]
p1_char = sys.argv[3] if len(sys.argv) > 3 else "zangief"
p2_char = sys.argv[4] if len(sys.argv) > 4 else "gen"

e = E(cue=cue)
e.step(1400)
e.tap("start", 4, 300)
e.tap("start", 4, 300)
e.tap("start", 4, 540)
e.tap("cross", 4, 120)
e.tap("cross", 4, 120)
if e.f < 3150:
    e.step(3150 - e.f)
e.tap("down", 4, 25)
e.tap("cross", 4, 540)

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
e.tap("start", 4, 10)

# Measure exact load time from Start press until battle stage finishes loading
# (detects transition out of black loading screen: nonblack > 0.12 after seeing < 0.08)
f_start = e.f
saw_vs = False
saw_black = False
load_f = None
for s in range(1, 1600):
    e.step(1)
    if s % 5 == 0:
        im = np.array(e.image())
        nb = (im.sum(axis=2) > 30).mean()
        if not saw_vs and nb > 0.20:
            saw_vs = True
        elif saw_vs and not saw_black and nb < 0.08:
            saw_black = True
        elif saw_black and nb > 0.15:
            load_f = e.f - f_start
            break

e.step(260)  # finish intro + Round 1 / Fight!

# Active combat benchmark (300 VSync frames): also exercise Gen stance switch (L1 = 3P)
vs0 = e.u32(0x8018D5BC)
btns = ["right+square", "right+triangle", "circle", "up+right+cross", "left+square", "down+circle"]
changed = 0
prev = np.array(e.image())
for f in range(300):
    b1 = btns[(f // 15) % len(btns)] if (f % 15) < 6 else ""
    b2 = btns[((f + 45) // 15) % len(btns)] if ((f + 45) % 15) < 6 else ""
    e.step(1, b1, b2)
    cur = np.array(e.image())
    if not np.array_equal(cur, prev):
        changed += 1
        prev = cur
vs1 = e.u32(0x8018D5BC)
shot = e.shot(f"bench_{tag}_{p1_char}_vs_{p2_char}")
print(f"[{tag}] {p1_char} vs {p2_char}: load={load_f}f ({load_f/60.0:.2f}s) | vsync_ticks={vs1-vs0}/300 | unique_frames={changed}/300 | shot={shot}")
