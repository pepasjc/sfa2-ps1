"""Verify Street Fighter Alpha 2 (PS1) combat, sprite banks, and frame pacing."""
from __future__ import annotations
import sys
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

from pepa.emu.libretro import Emu
import paths


def main() -> None:
    cue = sys.argv[1] if len(sys.argv) > 1 else str(paths.OUT_CUE)
    tag = sys.argv[2] if len(sys.argv) > 2 else "patched"
    p1_moves = sys.argv[3] if len(sys.argv) > 3 else "zangief"
    p2_moves = sys.argv[4] if len(sys.argv) > 4 else "gen"
    ram8 = "--ram8" in sys.argv
    core = "swanstation" if ram8 else None

    shot_dir = paths.WORK / "emu"
    shot_dir.mkdir(parents=True, exist_ok=True)

    e = Emu(system="psx", core=core, ram8=ram8, log=False)
    try:
        e.load(cue)
        e.step(1400)
        e.tap("start", 4, 300)
        e.tap("start", 4, 300)
        e.tap("start", 4, 540)
        e.tap("cross", 4, 120)
        e.tap("cross", 4, 120)
        if e.frames < 3150:
            e.step(3150 - e.frames)
        e.tap("down", 4, 25)
        e.tap("cross", 4, 540)

        def pick(port: int, char: str) -> None:
            if port == 0:
                moves = {
                    "ryu": [],
                    "zangief": ["down", "right", "right", "right", "right"],
                    "sakura": ["down", "right", "right"],
                    "gen": ["down", "right"],
                }[char]
            else:
                moves = {
                    "ken": [],
                    "gen": ["down", "left", "left", "left"],
                    "sakura": ["down", "left", "left"],
                    "zangief": ["down"],
                }[char]
            for m in moves:
                e.tap(m, 4, 15, port=port)
            e.tap("cross", 4, 25, port=port)

        pick(0, p1_moves)
        pick(1, p2_moves)
        e.step(30)
        e.tap("start", 4, 10)

        f_start = e.frames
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
                    load_done = e.frames - f_start
                    break

        e.step(240)
        e.image().save(shot_dir / f"{tag}_{p1_moves}_vs_{p2_moves}_start.png")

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

        shot_path = shot_dir / f"{tag}_{p1_moves}_vs_{p2_moves}_combat.png"
        e.image().save(shot_path)
        ram = e.allram()
        dsm_hits = []
        raw_hits = []
        for magic, out in ((b"DSM1", dsm_hits), (b"8WAR", raw_hits)):
            pos = 0
            while True:
                pos = ram.find(magic, pos)
                if pos == -1:
                    break
                out.append(hex(0x80000000 + pos))
                pos += 4
        print(f"  'DSM1' in live RAM: {dsm_hits}  '8WAR' in live RAM: {raw_hits}")
        load_s = f"{load_done/60.0:.2f}s" if load_done is not None else "N/A"
        print(f"[{tag}] {p1_moves} vs {p2_moves}: load={load_done}f ({load_s})  combat={changed}/300 ({changed*60.0/300.0:.1f} fps)  shot={shot_path}")
    finally:
        e.close()


if __name__ == "__main__":
    main()
