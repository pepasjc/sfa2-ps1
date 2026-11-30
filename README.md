# Street Fighter Alpha 2 & Alpha 2 Gold (PS1) — Full Frame Restoration, Fast-Load & EX Options

Restores **all cut mirror-match animation tiles** on a **stock 2 MB PlayStation 1 console** for both **Street Fighter Alpha 2** (`SLUS_002.58`, **+5,296 tiles**) and **Street Fighter Alpha 2 Gold** (`SLUS_005.84` / *Street Fighter Collection Disc 2*, **+7,520 tiles**), while **reducing CD-ROM battle load times**, maintaining **full 60 FPS**, and adding an in-game **EX Options + Built-in Achievements + Hidden Characters Unlocked** overlay — with **zero arcade ROMs required** (all non-mirror characters were CPS2-audited and verified to already have 100% of their arcade tiles on disc).

## What Was Restored

### Street Fighter Alpha 2 (`SLUS_002.58`)
On PlayStation 1, Capcom shipped full-frame mirror-match character packs (`PL15.PAC` Sakura, `PL16.PAC` Zangief, `PL17.PAC` Gen) that only loaded during mirror matches because the stock sprite compression and 96 KB P2 overlay slot (`0x801c8000`) couldn't fit two full characters in 2 MB RAM.

This patch unlocks all three full characters in **every matchup (both P1 and P2)**:

| Character | Stock PS1 Tiles | Restored Tiles | Restored Gain | `.PAC` Disc Size (Stock → Restored) |
| --- | ---: | ---: | ---: | ---: |
| **Sakura** (`PL0D`/`PL0DX` ← `PL15`) | 6,288 | **6,736** | **+448 tiles** | 747,520 → 569,344 B (**-23.8%**) |
| **Zangief** (`PL10`/`PL10X` ← `PL16`) | 6,672 | **9,648** | **+2,976 tiles** | 815,104 → 681,984 B (**-16.3%**) |
| **Gen** (`PL11`/`PL11X`/`PL13`/`PL13X` ← `PL17`) | 6,000 | **7,872** | **+1,872 tiles** | 763,904 → 628,736 B (**-17.7%**) |
| **All 24 Character Sprite Banks (`PL00..PL17`)** | — | — | **DSM1 Codec** | 9,345,704 → 5,069,712 B (**-45.8%**) |

### Street Fighter Alpha 2 Gold (`SLUS_005.84`)
Unlocks all **5 on-disc full mirror packs** (`PL1F..PL23`) in every matchup (both P1 and P2) and re-encodes all 36 character banks (`PL00..PL23`, including PS1/Saturn-exclusive Cammy `PL1E`) with `DSM1`:

| Character | Restored Mirror Pack | Restored Gain |
| --- | --- | ---: |
| **Zangief** (`PL10`/`PL10X`) | `PL1F` (Full Zangief) | **+2,976 tiles** |
| **Gen** (`PL11`/`PL11X`/`PL13`/`PL13X`) | `PL20` (Full Gen) | **+1,872 tiles** |
| **EX/Classic Zangief** (`PL15`/`PL15X`) | `PL21` (Full EX Zangief) | **+1,776 tiles** |
| **Sakura** (`PL0D`/`PL0DX`) | `PL22` (Full Sakura) | **+448 tiles** |
| **EX/Dark Sakura** (`PL1D`/`PL1DX`) | `PL23` (Full EX Sakura) | **+448 tiles** |
| **Total Restored** | **5 Mirror Packs** | **+7,520 full arcade tiles** |

- **Verified Performance (Beetle PSX, Stock 2 MB Hardware)**: Zangief vs Gen stock `696f (11.60s)` → restored **`644f (10.73s)` (-0.87s faster even with +4,848 extra tiles!)**, locked **60 FPS** (`296/300` unique combat frames).

## EX Options, Built-in Achievements, Balance & Hidden Characters

**`ACHIEVEMENTS`** and **`EX OPTIONS`** are integrated directly into the **Main Menu (`MODE SELECT`)** in both games using SFA2's native Capcom arcade fonts, palettes, and menu SFX — matching the original **`OPTION MODE`** aesthetic on a clean black screen (and can also be toggled anytime mid-match with **`L2 + R2`** or **`SELECT + L2`**):
- **Main Menu (`MODE SELECT`) Order**:
  - **SFA2 (`SLUS_002.58`)**: `ARCADE MODE` / `VERSUS MODE` / `TRAINING MODE` / **`ACHIEVEMENTS`** / **`EX OPTIONS`** / `OPTION` / `BACKUP`
  - **SFA2 Gold (`SLUS_005.84`)**: `ARCADE MODE` / `VERSUS MODE` / `SURVIVAL MODE` / `AKUMA MODE` / **`ACHIEVEMENTS`** / **`EX OPTIONS`** / `OPTION` / `BACKUP`
- **`ARCADE FRAMES: ON / OFF` (Default: `ON`, Both Games)**:
  - Live toggle between the restored full mirror-match character packs (`+5,296` tiles in SFA2; `+7,520` tiles in SFA2 Gold) and the stock truncated PS1 character packs (packed contiguously into the unused `PL15..PL17` / `PL1F..PL23` disc pools with zero sector overflow) so players can A/B compare at any time.
- **`BALANCE: GOLD / SFA2` (Default: `GOLD`, SFA2 Gold Only)**:
  - Restores vanilla **Street Fighter Alpha 2** battle balance inside SFA2 Gold (`SLUS_005.84`):
    - **Alpha Counter threshold & cost**: restored from Gold's **1.5 bars (`72`)** back to vanilla SFA2's **1.0 bar (`48`)** (`0x8012CF74`, `0x8012FEBC`, `0x80141268`, `0x80141314`).
    - **Defender block meter gain**: restored from Gold's **`+2`** back to vanilla SFA2's **`+3`** (`0x8013ABD4`).
  - *(PS1 `SLUS_002.58` was CPS2-audited and already matches vanilla CPS2 SFA2 balance constants.)*
- **`HIDDEN CHARS: ON / OFF` (Default: `ON`, Both Games)**:
  - **SFA2 (`SLUS_002.58`)**: Natively unlocks **Shin Akuma** (`0x8016E862 = 0xFF`) and shortens the 3-second (`180`-frame) secret hold in Arcade, Training, and Versus Character Select to an instant 1-frame hold supporting **either `START` or `SELECT`** + attack button on **Chun-Li** (**Classic Chun-Li**) and **Akuma** (**Shin Akuma**).
  - **SFA2 Gold (`SLUS_005.84`)**: Natively unlocks **Cammy** (`0x8016D77F = 1`) and makes **Cammy playable in Versus, Arcade, and Survival modes** (highlight M. Bison and press `START` twice), plus grants 1× `START` direct selection for **Shin Akuma** (on Akuma), **Evil Ryu** (on Ryu), **EX Sakura** (on Sakura), **Classic Chun-Li** (on Chun-Li), and all EX characters.
- **Infinite Super**, **Achievement Popups**, **FPS Meter**, and **RetroAchievements-modeled Built-in Achievements** (**32 achievements / 375 pts** in SFA2; **36 achievements / 430 pts** in SFA2 Gold including Survival streaks and Cammy / Evil Ryu Arcade clears) with native scrollable/paged viewer and **lightweight 2-line centered Capcom-font battle popups** (XvSF/MvC style via native `MENU_TEXT_FN` — zero black box, zero `DrawSync`, zero GP0 PIO overhead, locked 60 FPS). Guarded against Attract/Demo mode (`HUMAN_MASK`), Training Mode, Round 1 start transitions, and `INFINITE SUPER`.
- **Real PS1 / MiSTer FPGA Hardware Safe**: All menus, popups, and FPS meter render 100% through the game's native OT text pipeline (`MENU_TEXT_FN`), boot stubs call BIOS `FlushCache()` (`A(44h)`), and the runtime lives in verified untouched RAM (`0x801d4000` in SFA2; split across untouched low RAM `0x8000c000` + `0x8000e600` in SFA2 Gold) completely isolated from character/menu/stage overlays and heap/BSS.

## Technical Highlights

1. **In-Place `DSM1` Sprite Decoder + Word-Level H/V Flip ([asm/sfa2_dsm.S](asm/sfa2_dsm.S))**:
   - Replaces SFA2's 2,524-byte stock tile decoder at `0x8011df48` with a 1,480-byte R3000 MIPS decoder using a zero-collision scratchpad row ring (`0x1f8003f0`).
   - Checks the `"DSM1"` magic header and seamlessly falls back to a compact stock-format decoder (Mode 0 raw, Mode 1 halfword LZ, Mode 2 64-bit zero-mask) for stage/misc sprite banks (`0x800fb100`).
2. **2 MB RAM Re-Architecture ([tools/build_sfa2.py](tools/build_sfa2.py))**:
   - Compressing all 24 character sprite banks with `DSM1` (-45.8%) shrinks the worst-case two-fighter sprite footprint from ~1.30 MB down to **649 KB** (`0x80010000..0x800d0000`, 119 KB spare).
   - Relocates the P2 character overlay slot from `0x801c8000` (96 KB) to `0x800d0000` (172 KB, `0x800d0000..0x800fb100`), giving both P1 (`0x801b0000`) and P2 (`0x800d0000`) full 128 KB+ overlay slots without touching the 120 KB stage buffer at `0x800fb100`.
   - Relocates all P2 overlays (`PL00X..PL14X`, plus full `PL15`/`PL16`/`PL17`) with an exact `.text`-bounded MIPS relocator (0-byte diff verified on `PL00..PL10 → PL00X..PL10X`), updates all 6 P1/P2 overlay pointer tables (`T0..T5`), Gen's Mantis↔Crane stance switch (`0x80132088`/`0x80132098`), and NOPs `PL15`'s hardcoded P2 `0x80010000` sprite-base store (`+0x3c`).
3. **Verified Performance (Beetle PSX, Stock 2 MB Hardware)**:
   - **Sakura vs Zangief**: Stock `13.50s` → Restored **`12.75s` (-0.75s faster even with +3,424 extra tiles!)**, **60 FPS** (`296/300` unique combat frames, exact parity with stock).
   - **Zangief vs Gen**: Stock `14.00s` → Restored **`12.33s` (-1.67s faster)**, full 60 FPS.
   - Visually verified pixel-perfect across `Zangief vs Gen`, `Sakura vs Zangief`, `Gen vs Sakura`, `Sakura vs Ken`, `Ryu vs Zangief`, `Ryu vs Sakura`, and `Zangief vs Zangief` mirror matches.

## Building

No copyrighted game files are included in this repository. Supply your own legally dumped USA `SLUS_002.58` (`disc/sfa2.bin` + `.cue`) and/or `SLUS_005.84` (`disc/sfa2_gold.bin` + `.cue`) disc images and configure `local_paths.json` with your `mipsel-none-elf-` toolchain path:

```bash
# Street Fighter Alpha 2 (SLUS_002.58) -> build/sfa2_restored.bin/.cue
python tools/build_sfa2.py

# Street Fighter Alpha 2 Gold (SLUS_005.84) -> build/sfa2_gold_restored.bin/.cue
python tools/build_sfa2_gold.py
```
