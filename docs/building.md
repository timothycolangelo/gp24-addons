# Building and installing the runtime

## Core library (any OS)

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Runtime (Windows)

Needs Visual Studio 2022 (C++ workload), CMake 3.22+, and a checkout of
[RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) that matches the UE4SS build
you install in the game.

```powershell
git clone --recursive https://github.com/UE4SS-RE/RE-UE4SS C:\src\RE-UE4SS
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64 `
      -DMAF_BUILD_RUNTIME=ON -DUE4SS_SOURCE_DIR=C:\src\RE-UE4SS
cmake --build build-win --config Release --target AddonFramework
```

> VERIFY: UE4SS's own build setup (submodules, required build configurations,
> exported target name) changes between releases. Follow the C++ mod section
> of the UE4SS docs for the version you pin, and update this page and
> `runtime/CMakeLists.txt` to match. Record the pinned UE4SS version here.

## Installing into the game

MotoGP 24 is Unreal Engine 4.27.

1. Install UE4SS into `MotoGP24/Binaries/Win64/` (VERIFY the exact folder for
   MotoGP 24's executable). Start the game once and confirm UE4SS's console appears.
2. In `UE4SS-settings.ini`, enable the GUI console (`GuiConsoleEnabled = 1`,
   `GuiConsoleVisible = 1`).
3. Create this layout under `ue4ss/Mods/`:

```
Mods/
  AddonFramework/
    enabled.txt
    dlls/main.dll          <- build-win/runtime/Release/main.dll
    Scripts/main.lua       <- runtime/lua/main.lua
    addons/                <- one folder per addon
    config/                <- created automatically
```

4. Add `AddonFramework : 1` to `Mods/mods.txt`.
5. Install addons with `python tools/maf.py install <addon> --game <MotoGP24 folder>`.

In milestone 1 the menu is the **Addons** tab in UE4SS's GUI window. The
true in-game overlay is milestone 2 (see [roadmap.md](roadmap.md)).
