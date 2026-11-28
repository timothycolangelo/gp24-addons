# Roadmap

## Known facts
- MotoGP 24 is built on Unreal Engine 4.27.
- The community already ships `.pak` asset mods for it.

## Assumptions to check (tagged `VERIFY` / `GUESS` in code)
- UE4SS injects into MotoGP 24 and finds its UObject/engine offsets (UE 4.27 is well supported, but custom engine builds sometimes need an AOB signature override).
- No anti-tamper blocks DLL injection in offline play.
- The UE4SS C++ API in `runtime/src/mod.cpp` matches the UE4SS version we pin.
- The UObject class/property names in the example addon are placeholders.

## Milestone 0: prove the toolchain on the game
- [ ] Install UE4SS, confirm the console opens in MotoGP 24.
- [ ] Run the object dumper; commit a short notes file on useful classes (bike, tyres, physics, HUD) to `docs/game-notes.md`.
- [ ] Build `main.dll`, see "N addon(s) loaded" in the UE4SS log.

## Milestone 1: working framework (menu in UE4SS GUI window)
- [ ] Addons tab shows the example addon; edits reach `on_change` in Lua.
- [ ] Settings persist across restarts.
- [ ] Replace the example addon's placeholder classes with real ones.
- [ ] Windows CI job that builds `main.dll`.

## Milestone 2: in-game overlay
- [ ] Hook the game's DX11/DX12 Present (e.g. kiero + MinHook) and render `render_addon_menu()` over the game.
- [ ] Hotkey to toggle (default F8, configurable), input capture while open, gamepad navigation.

## Milestone 3: authoring quality
- [ ] Hot reload of an addon's script and manifest.
- [ ] Optional C++ addons (DLL exporting a small C ABI) for performance-heavy work.
- [ ] Per-profile settings (e.g. per bike class).
- [ ] Release workflow that packages the runtime + example addon as a zip.
