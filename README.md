# Shox: Rally Reinvented on Linux

A source port build kit for the **European PlayStation 2 edition of Shox** on the ROG Ally with Bazzite. It builds a Linux executable from your own disc and connects the recompiled game to the paraLLEl-GS Vulkan renderer.

| Feature | Tested configuration |
| --- | --- |
| Game | European PAL release, serial `SLES-51144`, executable CRC `78FFA39F` |
| Race graphics | 1920Ã—1080 render target and 1920Ã—1080 screen output, native widescreen flag |
| Image quality | Eight subpixel samples, preserving samples when the game copies its scene to draw the HUD. The final pass resolves these samples to the widescreen image. Menus and video can use lower-resolution source material. |
| Opponents | Choose 50%–100% of the original target pace in steps of 5%. A fresh installation starts at 100%. |
| Controls | RT to accelerate, LT to brake, left stick to steer |
| Saves | Play resumes automatically from the latest snapshot. The game saves on memory card writes, about every 30 seconds of play, and on a normal exit. F5/F8 remain available for manual snapshots. |

## Build and play

Use your own dump of the European PS2 disc. For a BIN/CUE dump, keep both files together and pass the CUE. Extract compressed archives first. The script checks the disc identifier and boot executable before building.

On x86-64 Linux you need Git, Bash, Python 3, curl, unzip, util-linux, GNU coreutils, CMake, Ninja, a Clang toolchain with C++20 `<format>`, SDL2 development files and a working Vulkan driver. On Bazzite you can build in a development container with the project and disc mounted, then run the launcher on the host. Build and run against compatible Linux system libraries.

```bash
git clone https://github.com/Cyberbonzo/Shox-Rally-Reinvented.git
cd Shox-Rally-Reinvented
./build.sh "/path/to/Shox (Europe).cue"
./jogar.sh
```

The build downloads pinned upstream sources and the community widescreen patch, converts the disc, and builds the renderer and game locally. Allow time for compilation and for up to two headless discovery runs. Set `PS2_JOBS` to adjust build parallelism. In Steam, add `jogar.sh` as a non-Steam game, name the shortcut **Shox: Rally Reinvented**, and use the native Linux launch configuration.

## Automatic saves

The launcher keeps your career, cars, money, records and current position together by saving the entire running session. It alternates between two files in `save/autosave/` and keeps the original memory card in `save/shox.ps2`. On startup it loads the newest snapshot and tries the previous one if the newest cannot be read. A forced shutdown can lose changes since the last completed snapshot. Back up the entire `save/` directory while the game is closed.

## Cheats

Press **R3** (click the right stick) to pause and open **Shox Cheats**. Use the D-pad up or down to highlight an option and left or right to change it. Press R3 again to return to the game. On a keyboard, open **F1 → Cheats** and use the arrow keys. The launcher remembers the choices for this game in `save/cheats.ini`.

- **Dynamic difficulty** starts each race at 100%. Every 5 consecutive racing seconds in first place adds 1 percentage point to the opponents' target pace, up to 150%. Every 5 consecutive seconds in second place or lower subtracts 1 point, down to 50%. Taking or losing the lead restarts the five-second count. Moving between positions behind the leader keeps the count going. The current percentage appears in the menu. Turning this off restores the saved manual pace.
- **Opponent speed** sets the target pace for computer-controlled cars. 100% uses the original calculation. Your car keeps its original acceleration and steering. Braking, corners and catch-up still affect the opponents' actual speed.
- **Zones & Shoxwave +5s** adds five seconds to each gold, silver and bronze deadline. It also slows the Shoxwave between gates, using each leg's own driving-line time to add five seconds to its reference travel time. The wave keeps its temporary boosts and reacts to the player during the chase. Toggle the option in a race to change both effects when you resume.
- **Max money** shows **999,999,999** and lets you spend from that balance. Your real career bank stays in the save. Turn Max money off to see your previous balance, including after purchases or restarting the game. Cars purchased with the option on stay in your garage. If the earlier cheat already overwrote your bank, its previous amount can be recovered from a pre-cheat backup.
- **Unlock all cars** lets you choose the playable cars in the garage. Re-enter car selection after changing this setting to refresh the list.

## Performance on the ROG Ally

The PAL game targets 50 Hz. Replaying the same 300-frame sections on a Ryzen Z1 Extreme gave the following frame times. Lower values are better.

| Race section | Earlier 1080p renderer | Current renderer |
| --- | ---: | ---: |
| Forest | 16.3â€“17.4 ms | 11.2â€“11.4 ms |
| Coast | 21.1â€“21.3 ms | 14.1â€“14.2 ms |

A separate on-screen snow race averaged 50.0 FPS over 24 readings. These measurements cover the listed sequences. Graphics load varies by scene. A clean build from this kit was also tested on the Ally by resuming a forest race. The runtime reported 1920Ã—1080 for both the raster and the output, and the captured frame measured 1920Ã—1080.

## Upstream work

- Static recompilation, input, audio and runtime. [ps2-native-recomp](https://github.com/exoteric33/ps2-native-recomp/tree/119179593a43ce7b003f2808dcfa5ac9de4587ac)
- Vulkan GS rendering. [paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs/tree/cc6184af7e0c03da603045ca371ffa5dae9b0655)
- European widescreen patch by PeterDelta. [PCSX2 community patch](https://github.com/PCSX2/pcsx2_patches/blob/9da5986f561469f12616b52c0afdfb577aba4f0d/patches/SLES-51144_78FFA39F.pnach)

Only the build kit and renderer changes are distributed here. Supply the original disc data locally. Shox and its game assets belong to their respective rights holders. See [LICENSE](LICENSE) for the source licenses.
