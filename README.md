# pvz2-windows

A community Windows port built locally from your own copy of Plants vs. Zombies 2. This is a work in progress. It includes the opening, four tutorials, Ancient Egypt and the ten main Pirate Seas days. Pirate Seas side content and later worlds are unfinished.

## Start playing

1. Extract the full folder to a writable location on Windows 10 or 11 x64. A short path such as `C:\Games\pvz2` works well. Open **pvz2-launcher.exe**. If you have the source edition, open **Start.cmd** to build and launch it with the Windows .NET Framework compiler.
2. Drop your original **North America 1.6.2 APK** and **main.7.com.ea.game.pvz2_na.obb** on the window or use **Browse**. The two files can stay in their original folders. You can also place one APK and one OBB in a local `inputs` directory before opening the launcher.
3. Choose **Build game** or **Set up & build**. Review the tools listed in the confirmation and approve the installs you want. Allow several minutes and about 12 GB of working space, plus room for any missing Visual Studio tools. **Build log** shows the current step.
4. Choose **Play**. On later visits, open **pvz2-launcher.exe** or run **build/Release/pvz2-windows.exe** directly. Existing gardens stay on the PC. After you update the source, close the launcher, open **Start.cmd** again and choose **Rebuild**.

The launcher checks SHA-256 before importing. The high-resolution title banner comes from the local expansion. A type-only banner appears before the first import. In-game music and sound are embedded in the private build. The standalone music library is generated beside it for the Soundtrack menu.

## Supported game files

| Input | SHA-256 |
| --- | --- |
| North America 1.6.2 APK, November build | `238ad8d39fd3beb6fa72a547667b0aa8af01d9d12fed938fb2c724d5045fc0b4` |
| main.7.com.ea.game.pvz2_na.obb | `c849c0673264362f362cf0205931a5c8954c65519040a8e3631a86823dc185b0` |

Only this pair is tested and accepted. Renaming the files is fine. A different release or repack needs a compatible importer. No APK, OBB, game artwork or audio is downloaded by the setup.

## What setup installs

The launcher uses Windows .NET Framework 4.8. When needed, it offers to install Python 3.12 x64, CMake and Visual Studio 2022 Build Tools with [Desktop development with C++](https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=vs-2022) through Windows Package Manager. The compiler installation may require administrator approval. Setup also installs the pinned NumPy and Pillow wheels from PyPI into a private virtual environment and checks the Windows x64 [vgmstream r2168](https://github.com/vgmstream/vgmstream/releases/tag/r2168) ZIP against its published SHA-256 before extraction.

If Windows Package Manager is unavailable or the compiler is already partially installed, use Visual Studio Installer to add MSVC v143 x64/x86 and a Windows 10 or 11 SDK. Install 64-bit Python 3.12 and CMake 3.21 or newer, then reopen Start.cmd. For a manual decoder download, place **vgmstream-win64.zip** from that exact release in **inputs**. If downloads fail, see **Build log** and `.local/launcher.log`. Close the game before rebuilding.

### Command line

With the prerequisites installed, open PowerShell in this folder and run

```powershell
py -3.12 -B build.py --apk "D:\Games\my-copy.apk" --obb "D:\Games\main.7.com.ea.game.pvz2_na.obb" --auto-decoder
```

- **--check** verifies only the two game files. **--reselect** ignores remembered paths.
- **--test** adds the native test runner, verifies all ten Pirate Seas wave tables against the expansion and runs the campaign checks using temporary saves. Run `build\Release\port-test.exe --pair-pacing` to measure frame pacing on your machine.
- **--non-interactive** disables file pickers. **--system-python --decoder "C:\Tools\vgmstream\vgmstream-cli.exe"** uses already installed Python packages and a local decoder without automatic downloads. Use an extracted copy with its DLLs.
- **Setup.cmd** runs the command-line builder with file pickers if you already have Python and CMake.

## Packaging the launcher

Run `py -3.12 -B package.py` to create two ZIP files in **dist**. **pvz2-windows-launcher.zip** includes the ready-to-open launcher and the code needed to build the game. **pvz2-windows-source.zip** contains code and instructions only. Neither requires game files to create. Extract the full folder before launching. The compiled launcher is unsigned.

## Keep game content private

The build reads both files locally. Your remembered paths, decoder and launcher art are in `.local`. The `build` directory contains the executable, the soundtrack, test captures and imported data. Keep those directories, logs, local saves and original game files out of commits and public releases. Share the source and launcher code only. The executable contains assets from the game.

This unofficial project is unaffiliated with EA and PopCap. Game assets and trademarks belong to their respective owners.
