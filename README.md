# Snoopy's Revenge

A retro Windows console puzzle-action game written in **C11**, inspired by *Snoopy's Magic Show*. Guide Snoopy across `10 x 20` arenas to rescue **Woodstock and his flock (4 birds)** within `120 seconds`, overcome traps and bouncing cannonballs, battle **The Red Baron**, or generate unlimited solvable rooms with the seed level generator.

[![Build and Test](https://github.com/hmzabrd/snoopy-revenge-c/actions/workflows/ci.yml/badge.svg)](https://github.com/hmzabrd/snoopy-revenge-c/actions/workflows/ci.yml)

## Highlights

- **Campaign:** Five handcrafted levels followed by a multi-phase Red Baron boss fight.
- **Procedural levels:** Deterministic seeds use FNV-1a and xorshift32; generated rooms are checked for solvability with breadth-first search (BFS).
- **Console renderer:** Animated, multi-color `4x2` sprites rendered through a double-buffered Win32 console.
- **Audio:** A software chiptune synthesizer using Windows `waveOut` audio.
- **Arcade features:** High scores, save/load slots, password level selection, and Normal/Hardcore difficulty.
- **Automated tests:** Headless tests cover level integrity, seed determinism and solvability, physics, boss combat, scoring, and save/load behavior.

## Campaign

| Stage | Title | Main mechanics |
|---:|---|---|
| 1 | The Doghouse Garden | Breakable crates, mystery crates, bouncing ball |
| 2 | Locked Corridors | Push-once blocks, spikes, teleporters |
| 3 | Frozen Ricochet | Sliding ice blocks, twin bouncing balls |
| 4 | Phasing Labyrinth | Timed phase walls and portal combinations |
| 5 | Red Baron's Lair | Boss fight, bark shots, crush blocks, cages |

## Controls

| Key | Action |
|---|---|
| `W/A/S/D` or arrow keys | Move |
| `Space` or `E` | Smash a crate in front of Snoopy |
| `F` | Fire a charged bark shot at the boss |
| `P` | Pause or resume |
| `M` | Mute or unmute audio |
| `K` or `F5` | Save the current run and return to the menu |
| `Esc` | Return to the menu or cancel a prompt |
| Arrow keys + `Enter` | Navigate menus |

## Requirements

- Windows 10 or 11
- MSYS2 UCRT64 with MinGW-w64 GCC and `mingw32-make`

## Build, run, and test

From an MSYS2 UCRT64 terminal:

```bash
mingw32-make all
mingw32-make run
mingw32-make test
```

The project links against Windows system libraries including `winmm`, `kernel32`, and `user32`.

## Project structure

```text
.
├── .github/workflows/ci.yml
├── include/       # Public module headers
├── src/           # Game, audio, rendering, menu, save implementations
├── levels/        # Campaign level data
├── tests/         # Headless automated tests
├── Makefile
└── README.md
```

## Technical notes

The game uses a Win32 console renderer and Windows audio APIs, so it is currently designed for Windows rather than being a portable terminal game.
