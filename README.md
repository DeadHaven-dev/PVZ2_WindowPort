# pvz2-windows

Build the native Windows game from your own North America APK and OBB. The launcher accepts 13.6.3 and 1.6.2. If you have both, import 1.6.2 once, then build 13.6.3. The launcher remembers the original pair locally and reuses its art, audio and story in the 13.6.3 executable. Keep both pairs on this computer for future rebuilds.

**Play** starts the intro on a new garden. Choose **Play Through** or **Skip Over** at the tutorial prompt. Play resumes the next unfinished lesson. You can also skip from the pause menu during a lesson. After you finish or skip the tutorial, Play opens **Worlds**. Skipping leaves your clear history intact. To revisit a lesson, use **Options > Tutorial replays**. With both imports, choose **Lawn practice** there for the five additional lessons after finishing or skipping the tutorial.

**Worlds** centers one of eleven islands in the time portal. Drag the islands, use the mouse wheel or arrow keys, or choose a dot. Click the center island or press **Enter** to open its day map. Select **Preview** or **Review** (keyboard **I**) to see the lawn, plants and unlock requirement. **Esc** closes the preview. Peppers show difficulty and the counter shows Adventure days cleared. You can explore a locked map without skipping days.

The launcher prefers the saved 13.6.3 file pair when both versions are available. **Browse** and drag and drop still accept matching files. On the Worlds screen, players with both imports can highlight Ancient Egypt or Pirate Seas and press **C** to revisit the earlier story. Story progress stays separate. Choose **Adventure** on a story map or press **B** to visit its 13.6.3 map.

With both imports, the active player keeps story progress, battle wins and the last selected world in the same profile under `%LOCALAPPDATA%\PvZ2WindowsTutorial`. Earlier 13.6.3 wins are imported by player slot. The original unsuffixed file belongs to player one. On a 13.6.3-only install, Play starts or resumes the five lawn lessons directly. Choose **Skip tutorial** on the lawn or while paused to go straight to Worlds. This edition uses `%LOCALAPPDATA%\pvz2-windows`.

## Adventure in 13.6.3

All eleven Adventure maps include the numbered routes, rewards and boss locations from the supplied world data. The 312 world days and five lawn lessons have separate map and battle records. Green markers open the next battle, stars show replayable wins and gray markers indicate locked days or previews. You can look around every world. Each win unlocks the next day. Skipping the tutorial starts Adventure in Egypt. Older saves retain their wins, and clearing any gaps in order advances the route. Drag the islands to pan, click a dot on the route strip to jump, use the wheel or arrow keys to move one day, or press **Home** or **End** to visit either end of a route. Previewing a day never awards progress.

The main route covers all 312 Adventure days through Modern Day 34, plus five lawn lessons. The importer lists all 317 battles in `build-13.6.3/Release/content/levels.tsv` and unresolved scenery references in `map-art.tsv` beside it.

Ancient Egypt Day 1 starts with a Plant Food lesson. Feed the Peashooter, collect the leaf from the glowing mummy, then pick your seeds. The Peashooter and two Wall-nuts stay for the battle. Replays and **Skip lesson** go straight to an empty lawn after seed selection. In the combined build, turn off **Garden upgrades** in Options to disable bonus starting sun, the fourth Plant Food slot and shovel bonuses. Planning in Last Stand always gives a full refund.

Day 2 deliberately starts with 17 plants, and Day 7 gives you 500 sun and a choice of seeds. Keep the Sunflowers alive on Days 15 and 20. Watch the plant limit on Days 17, 19 and 22. On Ancient Egypt Days 18 and 24, **Last Stand** gives you a fixed sun budget. Set up the lawn and use the shovel for a full refund before pressing **Start Onslaught** or **Enter**. Sky sun is disabled for these challenges. A first win on Day 21 adds 25 starting sun to regular Adventure battles. Day 25 brings the Sphinx-inator. Watch for the rocket reticle and interrupt a charge with damage or a plant using Plant Food. After the key appears, **Next world** opens Pirate Seas.

On Pirate Seas Day 12, use the five Coconut Cannons to score at least 3,000 points across 12 waves. Click a charged cannon or press **1** through **5** to fire. A shot that takes out 3, 5, 8 or 12 gulls earns a 2×, 3×, 4× or 5× multiplier. Letting a gull escape costs you a scoring opportunity. The 13.6.3 music settings keep the regular Pirate Seas track for this challenge. The four named combo events are missing from the supplied banks, so the game uses four available Crazy Dave recordings.

Days 14 and 22 are Last Stand battles. Protect the Spring Beans on Days 16 and 24. Days 17, 21 and 23 have timed defeat goals. Day 21 also tracks sun production and Day 23 has flowers to defend. On Day 25, the Plank Walker launches six Imps at a time. Hit it during the cannon windup to interrupt the volley. After winning, press **Continue** to open Wild West.

In Wild West, click a track to move its minecart and plant. Start Day 4 by planting the first Peashooter on a cart. Day 6 is a Last Stand challenge. Both challenges use their own music and victory cues. On Day 8, stack up to five Pea Pods on one cart. The conveyor adds Split Pea at wave 8. Use Lightning Reed against chickens and Spikeweed against charging bulls.

Pirate Seas Day 12 and Wild West Day 11 each add a 25% shovel refund on sun you paid. After Wild West Day 15, plant another matching nut over a damaged Wall-nut or Tall-nut to repair it. After Day 20, select Plant Food and click a recharging packet to make it ready. Protect all three Wall-nuts on Day 24 to earn Winter Melon. On Day 25, move your carts off the three marked squares before the rockets hit. Win the key and press **Next world** to open Frostbite Caves.

Frostbite Caves has 30 days. Use Hot Potato to melt a block or keep nearby plants warm with Pepper-pult. The slides redirect ground enemies. Plan your defenses before starting Last Stand on Days 12 and 28, protect the marked plants on Days 15, 23 and 27, and produce 2,500 sun on Day 24. On Day 30, break the Tuskmaster's ice armor to expose Zomboss. The key opens Lost City.

Lost City has 32 days. Plant on Gold Tiles for 50 sun on first use and every 20 seconds while occupied. Protect the flowers on Days 8 and 24, produce 5,000 sun on Day 12, and protect both A.K.E.E.s on Day 15. On Day 30 the first three columns are covered in mold. Defeat the Aerostatic Gondola on Day 32 to open Far Future.

Far Future has 25 days. Feed a plant on a Power Tile to send a pulse to plants on matching tiles. Wait for falling sun bombs to land to collect them safely. Clicking them in the air damages both sides. Prepare for Last Stand on Days 11 and 22. Win Day 20 to launch mowers by hand. On Day 25, watch for the Tomorrow-tron's targeting markers and keep the Power Tiles covered.

Dark Ages has 20 nights. Break marked graves for sun or Plant Food. Plan your Last Stand defenses on Nights 6 and 15. Feed Puff-shrooms to renew their lifespan on Night 12. Bring Sun Bean and Grave Buster for the 5,000-sun goal on Night 14. Protect the Magnet-shrooms on Night 19. On Night 20, interrupt the Dark Dragon's fire with Plant Food and win the key to open Neon Mixtape Tour.

The North America package references a timed Imp grave without its specific settings. Night 19 uses the standard timed grave settings. Potion toughness and some dragon positions and timings are approximations.

Neon Mixtape Tour has 32 days. Earn six plants on Days 1, 5, 9, 17, 21 and 26. Cactus and Electric Blueberry are on loan for specific challenges. Keep the Sunflowers alive long enough to make 2,000 sun on Day 9. Plan your Last Stand on Days 13 and 24. Watch the flower line on Day 21 and stay at or below 15 plants on Day 30. Break the speakers and take on five musical phases of Zomboss on Day 32 to reach Jurassic Marsh.

The game reads the jam changes, boss phases and animation cues from 13.6.3. Stage positioning, attack timings, collision distances and the mix of sampled musical transitions are approximations.

Jurassic Marsh has 32 days. Win Days 1, 4, 8, 17 and 23 to earn Primal Peashooter, Primal Wall-nut, Perfume-shroom, Primal Sunflower and Primal Potato Mine. Use Perfume-shroom to charm the dinosaurs in a lane. Grapeshot and Cold Snapdragon are challenge loans. Protect the flowers on Days 7 and 19, play without mowers on Day 16 and plan your Last Stands on Days 22 and 27. On Day 32, use Plant Food to interrupt the Mechasaur's laser. The key opens Big Wave Beach.

The 13.6.3 import supplies the 311 waves, 242 dinosaur events, plant properties, animations, music and boss action tables. The Windows simulation approximates some positions, targeting, roar speed, ricochets and timings. The Primal Potato Mine uses another Potato Mine sound in the supplied bank. Two Stegosaurus cues have no matching events in that bank. Exact Android playback and animation parity remain unverified.

Big Wave Beach has 32 days. Win Days 1, 6, 11, 19 and 27 to earn Lily Pad, Tangle Kelp, Bowling Bulb, Guacodile and Banana Launcher. Chomper and Homing Thistle are challenge loans. Watch the high tide marker and put Lily Pads under plants before they drown. On Days 8 and 24, roll from behind the red line. Click a ready Banana Launcher and then its target. On Day 32, let the fan pull in Tangle Kelp or interrupt it with Plant Food. The key opens Modern Day.

The Beach import uses the 461 waves, 187 tide commands and 290 ambush zombies from 13.6.3, plant and enemy properties, animation clips, music and Sharktronic Sub action tables. Native timing, targeting, water movement, impacts, ricochets and sound mixing are approximations. The 13.6.3 music settings keep the regular Beach score for both types of Beach minigame. Some fin, board and Plant Food cues have missing or empty entries.

Modern Day has 34 days. Clear Days 1, 4, 10, 17 and 23 to earn Moonflower, Nightshade, Shadow-shroom, Dusk Lobber and Grimrose. Plant shadow plants near Moonflowers to power them up. Shrinking Violet and Escape Root are level-specific loans. Select a planted Escape Root and click another plant to switch positions.

On Days 8, 13, 22 and 27, swap adjacent plants by clicking both or dragging between them. Spend sun on whole-board upgrades or a shuffle. On Day 25 use Intensive Carrot on faded plants. Days 32 to 34 each select one rematch from the original groups of three, three and four bosses. A win counts toward Modern Day regardless of the arena.

The 13.6.3 files supply 288 waves, 19 rift placements, the Beghouled goals and upgrade prices, ten rematch scripts, animation clips and Wwise recordings. The Windows simulation approximates some attack and movement timings, shadow targeting, rift intervals when omitted, and Beghouled board and sun rules. Modern Day minigames keep the regular world score as specified by the 13.6.3 music settings. Some voice and action events are silent in the available sound banks.

### World map artwork

The renderer uses 15 depth layers from the 13.6.3 world settings. Individual decorations follow their own animation tracks, pauses and rotation rates. The 13.6.3 North America build 1072 import connects 2,356 of 2,562 scenery placements, including event decorations and scenery that appears after a boss defeat. Seven worlds reference 48 names absent from this package. Adventure leaves those references out, even when the earlier game contains art with the same name. Their presence in a map table alone does not show whether Android displays them.

To check a local pair after setting up the build tools, run `python -B source/check_maps.py "game.apk" "game.obb" "map-audit"` with your file paths. Add `--earlier "older.obb"` to compare IDs with another version separately. The command reads the game archives and writes a summary, per-world totals, unresolved IDs and texture coverage to the selected directory. It does not change the game or import older artwork.

### World stamps and profiles

A first-clear piñata gives coins and one or more world stamps. Open **World stamps** on the day map to find each missing plant's day. Completing a set of 2 to 10 different stamps pays an extra 100 coins per member once. Earlier receipts count toward your album and keep their old rewards. Clearing plant unlock stages still earns playable plants.

In the combined build, **Options** → **Reset Progress** opens a three-player picker. Choose a player and confirm with **BRAINZZZZ!** to clear that player's progress. **NOOOO!!!** returns to the picker. The profile name, settings and the other two gardens are preserved.

### Choose your plants

A plant keeps its home world's packet design in the 13.6.3 chooser and on the lawn. Use the wheel, drag the grid or press **Page Up** and **Page Down** for large collections. You can select an affordable packet while it recharges. It stays selected if you try the lawn too early. Click again once it is ready to plant.

Both campaigns start seed selection with an empty tray, including retries. Click a packet to add it, click it again or click its tray slot to remove it. **Let's Rock!** begins the battle once the tray is full. Scripted lessons and conveyor belts still supply their own plants. Adventure starts with the five tutorial plants. Win the marked days to unlock more. Challenge loans last only for that lawn. Move with **WASD** or the arrow keys and press **Space** to toggle a packet. The number row and numpad select the first ten choices in order. Use **Backspace** to undo and **Enter** to confirm.

Click a packet or press 1–9, then click the lawn. You can also move with **WASD** or the arrows and plant with **X** or **Enter**. Press **Q** for the shovel, **E** for Plant Food and **C** to collect one safe pickup. Click sun and Plant Food drops to collect them. Drag Plant Food onto a plant or click the leaf and then the plant. Right-click cancels a selection. **F** toggles double speed, **M** toggles audio and **Space** pauses. Use **Esc** to go back. Open the hammer for the changelog.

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

On launch and when you select **Check for updates**, the launcher checks the [latest published release](https://github.com/DeadHaven-dev/PVZ2_WindowPort/releases/latest). Drafts, prereleases and ordinary pushes to main do not trigger an update. Offline play remains available.

Publish **pvz2-windows-source.zip** from package.py for small game updates. The launcher also supports **pvz2-windows-launcher.zip** and the original **PVZ2Launcher.zip**. It prefers them in that order. It checks GitHub's SHA-256 digest and extracts only the build scripts, requirements and source. When none of these assets is present, it downloads GitHub's source ZIP for the commit pinned by the release tag.

**Update** replaces **Play** for a new release. Confirm to build under .local/versions. The new game becomes active only after a successful build. If the launcher needs moved files or missing build tools, **Play installed** starts the existing game. A successful rebuild saves the new input paths. Prior installations and local edits stay in place. The launcher itself stays at its installed version. A Git clone uses its HEAD as the baseline. Use the published launcher bundle with a REVISION file if Git is unavailable.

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
