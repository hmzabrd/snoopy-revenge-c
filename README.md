# Snoopy's Revenge

A retro Windows console puzzle-action game written in **C11**, inspired by *Snoopy's Magic Show*. Guide Snoopy across `10 x 20` arenas to rescue **Woodstock and his flock (4 birds)** within **120 seconds**, overcome traps and bouncing cannonballs, battle **The Red Baron** in the final boss stage, or generate unlimited solvable rooms via the **Seed Level Generator**.

---

## Highlights

- **5 Handcrafted Campaign Levels + Final Boss Fight:** Progressive mechanics culminating in a 3-phase battle against **The Red Baron** (4 HP, telegraphed dash attacks, Scout Biplane minions, respawning mystery supply crates, and locked corner cages).
- **Deterministic Seed Level Generator:** Enter up to 8 case-sensitive characters (`A–Z`, `a–z`, `0–9`, `_`, `-`) or leave blank for random; hashed with **FNV-1a + xorshift32** and verified with **Breadth-First Search (BFS)** so every generated seed is guaranteed solvable.
- **Multi-Color Animated `4x2` Console Sprites:** Rendered in an `88 x 27` Win32 `CHAR_INFO` double buffer (`WriteConsoleOutputW`) for zero-flicker animations, colored tile backgrounds, level title cards, and a 60-segment countdown perimeter.
- **2-Channel `waveOut` Chiptune Audio:** Real-time 16-bit 22050 Hz software synthesizer mixing looping background music tracks (`Menu`, `Level`, and `Boss` themes) underneath frequency-swept & noise sound effects.
- **Retro Arcade Hall of Fame & Persistence:** Classic 3-letter (`[ A ] [ B ] [ C ]`) cabinet high-score entry (`scores.txt`), validated text save/load slots (`saves/*.sav`), password level jump, and **Normal / Hardcore (`1.5x`)** difficulty modes.
- **Automated Test Suite & GitHub CI:** Headless C test runner verifying level integrity, determinism and 100-seed BFS solvability, block physics, boss combat, scoring, and save round-trips via `.github/workflows/ci.yml`.

---

## Campaign Stages

| Stage | Title | Mechanics Introduced | Password |
| :---: | :--- | :--- | :--- |
| **1** | The Doghouse Garden | Breakable crates, Mystery crates, Bouncing ball | `DOGHOUSE` |
| **2** | Locked Corridors | Push-once blocks, Spike traps, Teleporter portals | `WOODSTOCK` |
| **3** | Frozen Ricochet | Sliding ice blocks, Twin bouncing balls | `ICEBLOCK` |
| **4** | Phasing Labyrinth | Blinking phase walls (3.0s / 2.1s cycle), Portal maze combos | `BLINKER` |
| **5** | Red Baron's Lair | 4-HP Red Baron Boss, Bark Shots, Crush blocks, Cages | `REDBARON` |

---

## Controls

| Key | Action |
| :--- | :--- |
| `W / A / S / D` or `Arrows` | Move Snoopy 1 tile orthogonally |
| `Space` (or `E`) | Smash Breakable / Mystery crate directly in front of Snoopy |
| `F` | Fire Bark Shot (`★`) at The Red Baron when charged |
| `P` | Pause / Resume (freezes timer, music, balls, and enemies) |
| `M` | Mute / Unmute music and sound effects |
| `K` or `F5` | Save current run to `saves/` and return to Main Menu |
| `Esc` | Return to Main Menu (or cancel text prompt) |
| `↑ / ↓` + `Enter` | Navigate menus and difficulty selection |

---

## Building & Running (Windows / MSYS2 UCRT64 GCC)

### Prerequisites
- Windows 10 / 11 (PowerShell, Windows Terminal, or Command Prompt)
- MSYS2 / MinGW-w64 `gcc` and `mingw32-make` (`winmm`, `kernel32`, `user32` system libraries)

### Build & Play
```powershell
mingw32-make all
mingw32-make run
```

### Run Automated Tests
```powershell
mingw32-make test
```

---

## Project Structure

```text
.
├── .github/workflows/ci.yml   # Windows CI build & test workflow
├── include/
│   ├── audio.h                # 2-channel waveOut chiptune mixer API
│   ├── config.h               # Tunable board, timing, keybinding & color constants
│   ├── console.h              # Double-buffered 4x2 renderer & input widgets
│   ├── game.h                 # Core simulation, physics, boss AI & scoring
│   ├── level.h                # Level loader, passwords & BFS seed generator
│   ├── menu.h                 # Interactive menu controller
│   ├── save.h                 # Validated save/load & top-10 leaderboard
│   └── types.h                # GameState, Ball, BossState & entity structs
├── src/                       # Modular C11 implementations
├── levels/                    # 5 progressive 10x20 campaign level grids
├── saves/                     # Runtime .sav files (gitignored)
├── tests/                     # Automated unit tests + headless console stub
├── Makefile
└── README.md
```
