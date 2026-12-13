# pvz2-windows

Build the native Windows game from your own North America APK and OBB. The launcher accepts 13.6.3 and 1.6.2. If you have both, import 1.6.2 once, then build 13.6.3. The launcher remembers the original pair locally and reuses its art, audio and story in the 13.6.3 executable. Keep both pairs on this computer for future rebuilds.

**Play** starts the intro on a new garden. Choose **Play Through** or **Skip Over** at the tutorial prompt. Play resumes the next unfinished lesson. You can also skip from the pause menu during a lesson. After you finish or skip the tutorial, Play opens **Worlds**. Skipping leaves your clear history intact. To revisit a lesson, use **Options > Tutorial replays**. With both imports, choose **Lawn practice** there for the five additional lessons after finishing or skipping the tutorial.

**Worlds** shows all eleven islands. Scroll or use the arrows to turn the page. Selecting any island opens its 13.6.3 day map. The counter below the island shows cleared Adventure days. Back returns to the same page of islands.

The launcher prefers the saved 13.6.3 file pair when both versions are available. **Browse** and drag and drop still accept matching files. On the Worlds screen, players with both imports can highlight Ancient Egypt or Pirate Seas and press **C** to revisit the earlier story. Story progress stays separate. Choose **Adventure** on a story map or press **B** to visit its 13.6.3 map.

With both imports, the active player keeps story progress, battle wins and the last selected world in the same profile under `%LOCALAPPDATA%\PvZ2WindowsTutorial`. Earlier 13.6.3 wins are imported by player slot. The original unsuffixed file belongs to player one. On a 13.6.3-only install, Play starts or resumes the five lawn lessons directly. Choose **Skip tutorial** on the lawn or while paused to go straight to Worlds. This edition uses `%LOCALAPPDATA%\pvz2-windows`.

## Adventure in 13.6.3

All eleven Adventure maps include the numbered routes, rewards and boss locations from the supplied world data. The 312 world days and five lawn lessons have separate map and battle records. Green markers open the next battle, stars show replayable wins and gray markers indicate locked days or previews. You can look around every world. Each win unlocks the next day. Skipping the tutorial starts Adventure in Egypt. Older saves retain their wins, and clearing any gaps in order advances the route. Drag the islands to pan, click a dot on the route strip to jump, use the wheel or arrow keys to move one day, or press **Home** or **End** to visit either end of a route. Previewing a day never awards progress.

The main route covers 76 consecutive Adventure days through Frostbite Caves Day 1, plus five lawn lessons. Frostbite Caves Day 2 is the first preview. There are 88 imported battles in total, including seven later stages that stay locked behind unfinished days unless already cleared. The remaining 229 stops are previews. See `build-13.6.3/Release/content/levels.tsv` for unsupported features by day. The importer lists unresolved scenery references in `map-art.tsv` beside it.

On Ancient Egypt Days 18 and 24, **Last Stand** gives you a fixed sun budget. Set up the lawn and use the shovel for a full refund before pressing **Start Onslaught** or **Enter**. Sky sun is disabled for these challenges. Day 21 offers Twin Sunflower and Melon-pult in the chooser. Its first win adds 25 starting sun to regular Adventure battles. Day 25 brings the Sphinx-inator. Watch for the rocket reticle and interrupt a charge with damage or a plant using Plant Food. After the trophy, **Continue** opens Pirate Seas and **World map** returns to Egypt.

Pirate Seas has Last Stand on Days 14 and 22. Protect both Spring Beans on Days 16 and 24. Days 17 and 21 have timed defeat goals, and Day 21 also tracks sun production. Click a charged Coconut Cannon on the lawn to fire. On Day 25, the Plank Walker launches six Imps at a time. Hit it during the cannon windup to interrupt the volley. After winning, press **Continue** to open Wild West.

In Wild West, click a track to move its minecart and plant. Start Day 4 by planting the first Peashooter on a cart. Day 6 is a Last Stand challenge. Both challenges use their own music and victory cues. On Day 8, stack up to five Pea Pods on one cart. The conveyor adds Split Pea at wave 8. Use Lightning Reed against chickens and Spikeweed against charging bulls.

Pirate Seas Day 12 and Wild West Day 11 each add a 25% shovel refund on sun you paid. After Wild West Day 15, plant another matching nut over a damaged Wall-nut or Tall-nut to repair it. After Day 20, select Plant Food and click a recharging packet to make it ready. Protect all three Wall-nuts on Day 24 to earn Winter Melon. On Day 25, move your carts off the three marked squares before the rockets hit. Win the trophy and press **Continue** to open Frostbite Caves.

### World map artwork

The renderer uses 15 depth layers from the 13.6.3 world settings. Individual decorations follow their own animation tracks, pauses and rotation rates. The 13.6.3 North America build 1072 import connects 2,356 of 2,562 scenery placements, including event decorations and scenery that appears after a boss defeat. Seven worlds reference 48 names absent from this package. Adventure leaves those references out, even when the earlier game contains art with the same name. Their presence in a map table alone does not show whether Android displays them.

To check a local pair after setting up the build tools, run `python -B source/check_maps.py "game.apk" "game.obb" "map-audit"` with your file paths. Add `--earlier "older.obb"` to compare IDs with another version separately. The command reads the game archives and writes a summary, per-world totals, unresolved IDs and texture coverage to the selected directory. It does not change the game or import older artwork.

### Choose your plants

Both campaigns start seed selection with an empty tray, including retries. Click a packet to add it, click it again or click its tray slot to remove it. **Let's Rock!** begins the battle once the tray is full. Scripted lessons and conveyor belts still supply their own plants. In 13.6.3 battles, choose among the supported plants allowed on that lawn. Use **1–9**, **0** and **F1–F10** in reading order, **Backspace** to remove the last packet or **Enter** to confirm.

Click a packet or press 1–9, then click the lawn. Click sun and Plant Food drops to collect them. Click a leaf and a plant to use Plant Food. Right-click cancels a selection. **F** toggles double speed, **M** toggles audio and **Space** pauses. Use **Esc** to go back. Open the hammer for the changelog.

The Windows code reads level definitions, seed stats, art, animation commands and audio from the local game files. It samples motion between compatible animation layers on a 60 Hz clock. Frame rate depends on the PC. Some special actions, terrain, rewards and music transitions are still in development.

## Earlier 1.6.2 campaign

The earlier build has its own opening, four tutorials, Ancient Egypt and the ten main Pirate Seas days.

- After Pirate Seas Day 5, continue to Day 6 or press **C** on the map for Cannons Away. The three medals unlock the 25% Shovel Bonus. Days 2, 4 and 7 offer **Practice** before battle. Press **T** to practice and **Esc** to return to your chosen seeds.
- Adventure uses fixed plant stats. Each garden can turn **Garden upgrades** off to disable extra starting sun, the extra Plant Food slot and shovel refunds while keeping all unlocks.
- **Assist** starts off. Plant Food still drops in battle and the Egypt power lesson is free. Turn Assist on in Options to allow coin purchases for extra leaves and powers.

## Start playing

1. Extract the full folder to a writable location on Windows 10 or 11 x64. A short path such as `C:\Games\pvz2` works well. Open **pvz2-launcher.exe**. If you have the source edition, open **Start.cmd** to build and launch it with the Windows .NET Framework compiler.
2. Drop your original **North America 13.6.3 APK** and **main.1072.com.ea.game.pvz2_na.obb** (or the matching 1.6.2 pair) on the window or use **Browse**. The two files can stay in their original folders. You can also place one APK and one OBB in a local `inputs` directory before opening the launcher.
3. Choose **Build game** or **Set up & build**. Review the tools listed in the confirmation and approve the installs you want. Allow several minutes and about 12 GB of working space, plus room for any missing Visual Studio tools. **Build log** shows the current step.
4. Choose **Play**. The launcher closes when the game starts. Keep the 13.6.3 executable and its **content** folder together. Use **Game folder** to open the selected installation.

The launcher verifies both files with SHA-256. The banner comes from the local expansion. A type-only banner appears before the first import.

## Updates

On opening, the launcher checks the public main branch of [DeadHaven-dev/PVZ2_WindowPort](https://github.com/DeadHaven-dev/PVZ2_WindowPort). Choose **Check for updates** to check again. If GitHub is unreachable the existing game can still launch. Only the repository and Git revisions are queried. The game files stay local.

**Update** replaces **Play** when a newer commit is available. Confirm to download the selected source and build it under `.local/versions`. The new game becomes active after a successful build. Prior installations and local edits stay in place. The launcher itself stays at its installed version. A Git clone uses its HEAD as the baseline. Use the published launcher bundle with a REVISION file if Git is unavailable.

## Supported game files

| Input | SHA-256 |
| --- | --- |
| North America 13.6.3 APK | `e5934db136afb9470b659d531d031fd5714afe6b1eece2c78fb2cafd48d85587` |
| main.1072.com.ea.game.pvz2_na.obb | `3441d149aeae8c92c06b8d6d048586f709387f6c65e52b70366f96562f73ad89` |
| North America 1.6.2 APK, November build | `238ad8d39fd3beb6fa72a547667b0aa8af01d9d12fed938fb2c724d5045fc0b4` |
| main.7.com.ea.game.pvz2_na.obb | `c849c0673264362f362cf0205931a5c8954c65519040a8e3631a86823dc185b0` |

Choose both files from the same release. Renaming the files is fine. A different release or repack needs a compatible importer. No APK, OBB, game artwork or audio is downloaded by the setup.

## What setup installs

The launcher uses Windows .NET Framework 4.8. When needed, it offers to install Python 3.12 x64, CMake and Visual Studio 2022 Build Tools with [Desktop development with C++](https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=vs-2022) through Windows Package Manager. The compiler installation may require administrator approval. Setup also installs the pinned NumPy and Pillow wheels from PyPI into a private virtual environment and checks the Windows x64 [vgmstream r2168](https://github.com/vgmstream/vgmstream/releases/tag/r2168) ZIP against its published SHA-256 before extraction.

If Windows Package Manager is unavailable or the compiler is already partially installed, use Visual Studio Installer to add MSVC v143 x64/x86 and a Windows 10 or 11 SDK. Install 64-bit Python 3.12 and CMake 3.21 or newer, then reopen Start.cmd. For a manual decoder download, place **vgmstream-win64.zip** from that exact release in **inputs**. If downloads fail, see **Build log** and `.local/launcher.log`. Close the game before rebuilding.

### Command line

With the prerequisites installed, open PowerShell in this folder and run

```powershell
py -3.12 -B build.py --apk "D:\Games\my-copy.apk" --obb "D:\Games\main.1072.com.ea.game.pvz2_na.obb" --auto-decoder
```

- **--index** selects the 13.6.3 pair for future launcher sessions and file checks. The paths in `.local/source.json` are separate from the native build settings in `.local/paths.json`.
- **--check** verifies the pair without saving any changes. **--reselect** ignores remembered paths.
- **--test** on 13.6.3 runs a muted gameplay and rendering check. See `native-check.txt` beside the game for animation, selection and timing results. Each `route-*.bmp` shows one world at every day position. On 1.6.2 the option adds the native test runner, verifies the ten Pirate Seas days and three Cannons Away wave tables against the expansion and runs the campaign checks using temporary saves. Run `build\Release\port-test.exe --pair-pacing` to measure frame pacing on your machine.
- **--non-interactive** disables file pickers. **--system-python --decoder "C:\Tools\vgmstream\vgmstream-cli.exe"** uses already installed Python packages and a local decoder without automatic downloads. Use an extracted copy with its DLLs.
- **Setup.cmd** runs the command-line builder with file pickers if you already have Python and CMake.

## Packaging the launcher

Run `py -3.12 -B package.py` to create two ZIP files in **dist**. **pvz2-windows-launcher.zip** includes the ready-to-open launcher and the code needed to build the game. **pvz2-windows-source.zip** contains code and instructions only. Neither requires game files to create. Extract the full folder before launching. The compiled launcher is unsigned.

## Keep game content private

The build reads both files locally. Your remembered paths, decoder and launcher art are in `.local`. Each `build*` directory contains the executable, the soundtrack, test captures and imported data. Keep those directories, logs, local saves and original game files out of commits and public releases. Share the source and launcher code only. The executable contains assets from the game.

This unofficial project is unaffiliated with EA and PopCap. Game assets and trademarks belong to their respective owners.
