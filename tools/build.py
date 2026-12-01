"""Unified build entrypoint for `pepa check` / `tools/build.py`.

Builds Street Fighter Alpha 2 (`SLUS_002.58` -> `build/sfa2_restored.cue/.bin`)
and, when the Gold dump is present, Street Fighter Alpha 2 Gold (`SLUS_005.84` ->
`build/sfa2_gold_restored.cue/.bin`).
"""
from __future__ import annotations
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import paths
import build_sfa2
import build_sfa2_gold


def main() -> int:
    build_sfa2.main()
    if paths.GOLD_IMAGE_BIN.is_file():
        build_sfa2_gold.main()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
