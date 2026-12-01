"""Benchmark Street Fighter Alpha 2 Gold (PS1, SLUS_005.84) load & 60 FPS."""
from __future__ import annotations
import sys
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

from pepa.emu.libretro import Emu
import paths


def bf(e: Emu) -> float:
    return float((np.array(e.image()).sum(axis=2) > 30).mean())


def main() -> None:
    cue = sys.argv[1] if len(sys.argv) > 1 else str(paths.GOLD_OUT_CUE)
    tag = sys.argv[2] if len(sys.argv) > 2 else "gold_patched"
    p1_char = sys.argv[3] if len(sys.argv) > 3 else "zangief"
    p2_char = sys.argv[4] if len(sys.argv) > 4 else "gen"
    ram8 = "--ram8" in sys.argv
    core = "swanstation" if ram8 else None

    shot_dir = paths.WORK / "emu"
    shot_dir.mkdir(parents=True, exist_ok=True)

    e = Emu(system="psx", core=core, ram8=ram8, log=False)
    try:
        e.load(cue)
        e.step(2200)
        for _ in range(8):
            e.tap("start", 6, 45)
        e.step(640)
        e.tap("cross", 6, 120)
        e.tap("cross", 6, 60)
        e.image().save(shot_dir / f"{tag}_01_menu.png")
        e.tap("down", 6, 25)
        e.tap("cross", 6, 540)
        e.image().save(shot_dir / f"{tag}_02_charsel.png")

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
        e.tap("cross", 4, 10)
        e.tap("start", 4, 10)

        f_start = e.frames
        saw_dark = False
        load_f = None
        for s in range(1, 1800):
            e.step(1)
            if s % 4 == 0:
                nb = bf(e)
                if not saw_dark and nb < 0.20:
                    saw_dark = True
                elif saw_dark and nb > 0.55:
                    load_f = e.frames - f_start
                    break

        e.step(240)
        shot_start = shot_dir / f"{tag}_start.png"
        e.image().save(shot_start)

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

        shot = shot_dir / f"{tag}_combat.png"
        e.image().save(shot)
        ls = f"{load_f/60.0:.2f}s" if load_f is not None else "N/A"
        print(f"[{tag}] SFA2 Gold ({p1_char} vs {p2_char}): load={load_f}f ({ls}) | unique={changed}/300 | start={shot_start} | combat={shot}")
    finally:
        e.close()


if __name__ == "__main__":
    main()
