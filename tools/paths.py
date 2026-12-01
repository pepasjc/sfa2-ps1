"""Project paths. Every tool imports these instead of building its own."""
from __future__ import annotations
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISC = ROOT / "disc"          # original dumps (not committed)
BUILD = ROOT / "build"        # patched output
WORK = ROOT / "work"          # scratch & caches
RELEASE = ROOT / "release"    # release patches
ASM = ROOT / "asm"
COMMON = ROOT / "common"
EX_ACH = COMMON / "ex_ach"

SYSTEM = "psx"

# Street Fighter Alpha 2 (USA, SLUS_002.58)
IMAGE_CUE = DISC / "sfa2.cue"
IMAGE_BIN = DISC / "sfa2.bin"
OUT_CUE = BUILD / "sfa2_restored.cue"
OUT_BIN = BUILD / "sfa2_restored.bin"
DSM_CACHE = WORK / "dsm_cache"
AUDIO_CACHE = WORK / "audio_cache"

# Legacy aliases expected by pepa testkit fixtures
IMAGE = IMAGE_CUE
OUT = OUT_CUE

# Street Fighter Alpha 2 Gold (USA, Street Fighter Collection Disc 2, SLUS_005.84)
_GOLD_DISC_BIN = DISC / "sfa2_gold.bin"
_GOLD_DISC_CUE = DISC / "sfa2_gold.cue"
_GOLD_WORK_BIN = WORK / "sfc2" / "sfc2.bin"
_GOLD_WORK_CUE = WORK / "sfc2" / "sfc2.cue"

GOLD_IMAGE_BIN = _GOLD_DISC_BIN if _GOLD_DISC_BIN.is_file() else _GOLD_WORK_BIN
GOLD_IMAGE_CUE = _GOLD_DISC_CUE if _GOLD_DISC_CUE.is_file() else _GOLD_WORK_CUE
GOLD_IMAGE = GOLD_IMAGE_CUE
GOLD_OUT_CUE = BUILD / "sfa2_gold_restored.cue"
GOLD_OUT_BIN = BUILD / "sfa2_gold_restored.bin"
GOLD_OUT = GOLD_OUT_CUE
GOLD_DSM_CACHE = WORK / "dsm_cache_gold"
GOLD_AUDIO_CACHE = WORK / "audio_cache_gold"
