# Source file guide

This guide maps the names currently used on the DE10-Nano to sensible repository locations. **The table is an upload plan, not a claim that every file is already checked in.**

| File on the board (`~/final`) | Destination | Purpose |
| --- | --- | --- |
| `halloween.c` | `halloween/halloween.c` | Current integrated playable Halloween game |
| `cobblestone_background.c` | `development/cobblestone_background.c` | Original background test |
| `player_graphics.c` | `development/player_graphics.c` | Player illustration |
| `player_movement.c` | `development/player_movement.c` | Earlier movement test |
| `keyboard_test.c` | `development/keyboard_test.c` | Keyboard-input test |
| `keyboard_movement.c` | `development/keyboard_movement.c` | Eight-direction player movement test |
| `shooting.c` | `development/shooting.c` | Shooting, ammunition and reload test |
| `shooting_backup.c` | `development/legacy/shooting_backup.c` | Earlier shooting snapshot |
| `zombie_graphics.c` | `development/zombie_graphics.c` | Approved green zombie graphic |
| `zombie_movement.c` | `development/zombie_movement.c` | Three pursuing zombies |
| `zombie_combat.c` | `development/zombie_combat.c` | Bullets versus zombies |
| `zombie_survival.c` | `development/zombie_survival.c` | Earlier integrated survival test |
| `video_original.c` | `drivers/video_original.c` | Known working video driver source |
| `halloween_video.c` | `drivers/halloween_video.c` | Experimental graphics-driver copy |
| `Makefile_graphics_backup` | `drivers/Makefile_reference` | Original driver build reference |

**Do not overwrite the latest board version of `halloween.c` with an earlier generated game-over test.** Review the latest source and back it up before transfer.

## What not to commit as primary source

- Executables such as `halloween`, `shooting`, `zombie_movement`
- Build objects and temporary build files (`*.o`, `*.mod.c`, `Module.symvers`)
- `video.ko` as the only copy of a driver: always preserve matching source and build instructions
- Removed experimental `sprite_test*` files

Keep original build artifacts as an optional separate archive if needed for reproducibility.

## Suggested development history

`development/` is deliberately separate from `halloween/`. These files are **standalone prototypes**, many with their own `main()` functions. Do **not** compile every `.c` file into a single executable; build each test on its own.

## Bringing the board sources to GitHub

The files on the DE10-Nano do not automatically appear in this repo. Transfer the contents of `~/final` to your laptop using network SCP/WinSCP, a USB drive, or a reliable serial transfer, then upload the `.c` source files into the destinations above. A ZIP is useful as a backup, but GitHub is easier to navigate when the files are uploaded individually.
