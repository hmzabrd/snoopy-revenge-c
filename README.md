# Snoopy's Revenge (*La revanche de Snoopy*)

A modular Windows console puzzle-action game written in **C11**. Guide Snoopy across `10 x 20` grid arenas to rescue **Woodstock and his flock (4 birds)** within **120 seconds**, defeat **The Red Baron** in the final boss level, or generate unlimited deterministic levels using the **Seed Level Generator**.

## Features
- **5 Progressive Campaign Levels** (`levels/level1.txt` – `levels/level5.txt`) introducing Breakable crates, Push-Once blocks, Traps, Teleporters, Sliding Ice blocks, Blinking phase walls, Multi-ball rooms, and the **Red Baron Boss Fight**.
- **Seed Level Generator:** Enter up to 8 alphanumeric characters (or leave blank for random) to deterministically generate a `10 x 20` level verified by **Breadth-First Search (BFS)** so all 4 birds are always reachable.
- **Multi-Color Animated `4x2` Sprites & 60-Segment Timer:** Solid-background console tile sprites, pixel-art Main Menu, and a Game Boy-style countdown perimeter rendered in a flicker-free Win32 `CHAR_INFO` double buffer (`WriteConsoleOutputW`).
- **Two-Channel `waveOut` Chiptune Audio:** Looping background music tracks (Menu, Level, and Boss themes) mixed in real time with frequency-sweep/noise sound effects and instant `M` mute toggle.
- **Retro 3-Letter Arcade Hall of Fame:** Classic `[ A ] [ B ] [ C ]` cabinet initial entry with arrow wheel cycling or direct typing, plus validated save/load slots (`saves/*.sav`) and Normal vs. Hardcore (`1.5x` score).

## Controls
| Key | Action |
| :--- | :--- |
| `W / A / S / D` or `Arrows` | Move Snoopy (1 cell orthogonally) |
| `Space` (or `E`) | Break Breakable / Mystery crate in facing direction |
| `F` | Fire Bark/Bone Attack Charge (`★`) in Boss Level |
| `P` | Pause / Resume (freezes timer, music, balls, and enemies) |
| `M` | Mute / Unmute music and sound effects |
| `K` or `F5` | Save game to file and return to Main Menu |
| `Esc` | Return to Main Menu (or cancel text prompt) |

## Build & Run (Windows / MSYS2 GCC)
```powershell
mingw32-make all
mingw32-make run
```

## Run Automated Tests
```powershell
mingw32-make test
```

## Project Layout
```text
├── include/     # Headers with [IN]/[OUT] docs (config, types, audio, console, level, game, save, menu)
├── src/         # Modular C11 sources (main, audio, console, level, game, save, menu)
├── levels/      # 5 progressive 10x20 campaign level grids
├── saves/       # Runtime .sav files
└── tests/       # Automated unit test suite + headless stub
```
