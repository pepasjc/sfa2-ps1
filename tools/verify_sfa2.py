import sys, os, struct
import numpy as np
sys.path.insert(0, r"C:\projects\sfa2-ps1\common")
from emu import E

cue = sys.argv[1] if len(sys.argv) > 1 else r"C:\projects\sfa2-ps1\build\sfa2_restored.cue"
tag = sys.argv[2] if len(sys.argv) > 2 else "patched"
p1_moves = sys.argv[3] if len(sys.argv) > 3 else "zangief"
p2_moves = sys.argv[4] if len(sys.argv) > 4 else "gen"

e = E(cue=cue)

# Cold-boot to Title Screen -> Mode Select -> Versus Mode -> Character Select
e.step(1400)
e.tap("start", 4, 300)
e.tap("start", 4, 300)
e.tap("start", 4, 540)
e.tap("cross", 4, 120)   # Title -> Mode Select
e.tap("cross", 4, 120)   # in case Title needed a second tap
# Wait until we are on Mode Select? No, earlier b03_charsel was MODE SELECT after:
# 1400 + 304 + 304 + 544 = 2552, then cross+94 = 2646, then cross+484 = 3130 -> MODE SELECT!
# So wait to frame 3150, tap down -> VERSUS MODE, tap cross, wait 450f for VS PLAYER SELECT!
if e.f < 3150:
    e.step(3150 - e.f)
e.tap("down", 4, 25)    # VERSUS MODE
e.tap("cross", 4, 540)  # wait for VS Character Select to load completely

# Grid (5 cols):
# Row 0: Ryu(0,0) Adon(0,1) Chun(0,2) Guy(0,3) Ken(0,4)
# Row 1: Dhalsim(1,0) Gen(1,1) Sakura(1,2) Rolento(1,3) Zangief(1,4)
# P1 starts at (0,0) Ryu; P2 starts at (0,4) Ken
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

pick(0, p1_moves)
pick(1, p2_moves)
e.step(30)
e.tap("start", 4, 10)  # PRESS START TO PLAY

# Measure exact battle load time:
# 1) VS screen appears -> 2) NOW LOADING (black) -> 3) Battle stage appears!
f_start = e.f
saw_vs = False
saw_load_after_vs = False
load_done = None
for s in range(1, 1500):
    e.step(1)
    if s % 10 == 0:
        im = np.array(e.image())
        nonblack = (im.sum(axis=2) > 30).mean()
        if not saw_vs and nonblack > 0.35:
            saw_vs = True
        elif saw_vs and not saw_load_after_vs and nonblack < 0.10:
            saw_load_after_vs = True
        elif saw_load_after_vs and nonblack > 0.35:
            load_done = e.f - f_start
            break

e.step(240) # wait for stage intro + Round 1 / Fight!
e.shot(f"{tag}_{p1_moves}_vs_{p2_moves}_start")

# Active combat benchmark (300 frames)
prev = np.array(e.image())
changed = 0
btns = ["right+square", "right+triangle", "circle", "up+right+cross", "left+square", "down+circle"]
for f in range(300):
    b = btns[(f // 12) % len(btns)] if (f % 12) < 5 else ""
    p2b = btns[((f + 60) // 12) % len(btns)] if ((f + 60) % 12) < 5 else ""
    e.step(1, b, p2b)
    cur = np.array(e.image())
    if not np.array_equal(cur, prev):
        changed += 1
        prev = cur

shot_path = e.shot(f"{tag}_{p1_moves}_vs_{p2_moves}_combat")
tcb = e.u32(0x80000108)
if tcb:
    regs = [e.u32(tcb + i*4) for i in range(40)]
    print(f"  [TCB @0x{tcb:08x}] r[28..39]={[hex(x) for x in regs[28:40]]}")
ram = e.allram()
pos = 0
dsm_hits = []
while True:
    pos = ram.find(b"DSM1", pos)
    if pos == -1: break
    dsm_hits.append(hex(0x80000000 + pos))
    pos += 4
print(f"  'DSM1' in live RAM: {dsm_hits}")
print(f"  DSM debug: in={e.u32(0x8000fff0)} out={e.u32(0x8000ffec)} a0=0x{e.u32(0x8000fff4):08x} a1=0x{e.u32(0x8000fff8):08x} a2=0x{e.u32(0x8000fffc):08x}")
load_s = f"{load_done/60.0:.2f}s" if load_done is not None else "N/A"
print(f"[{tag}] {p1_moves} vs {p2_moves}: load={load_done}f ({load_s})  combat={changed}/300 ({changed*60.0/300.0:.1f} fps)  shot={shot_path}")
