"""Benchmark Street Fighter Alpha 2 (PS1) load times and true 60 FPS combat."""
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
    p1_char = sys.argv[3] if len(sys.argv) > 3 else "zangief"
    p2_char = sys.argv[4] if len(sys.argv) > 4 else "gen"
    ram8 = "--ram8" in sys.argv
    core = "swanstation" if ram8 else None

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

        pick(0, p1_char)
        pick(1, p2_char)
        e.step(30)
        e.tap("start", 4, 10)

        f_start = e.frames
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
                    load_f = e.frames - f_start
                    break

        e.step(260)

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
        shot_dir = paths.WORK / "emu"
        shot_dir.mkdir(parents=True, exist_ok=True)
        shot = shot_dir / f"bench_{tag}_{p1_char}_vs_{p2_char}.png"
        e.image().save(shot)
        ls = f"{load_f/60.0:.2f}s" if load_f is not None else "N/A"
        print(f"[{tag}] {p1_char} vs {p2_char}: load={load_f}f ({ls}) | vsync_ticks={vs1-vs0}/300 | unique_frames={changed}/300 | shot={shot}")
    finally:
        e.close()


if __name__ == "__main__":
    main()
