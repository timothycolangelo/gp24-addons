# gp24-addons: MotoGP 24 Addon Framework

A framework that lets anyone write **addons** for MotoGP 24 and tweak each
addon's settings from a menu while the game runs.

- **Addons** are a folder with an `addon.json` manifest and a Lua script. The
  manifest declares the addon's parameters (toggles, sliders, dropdowns, text).
- **The runtime** is a [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) C++ mod.
  It discovers addons, validates them, stores parameter values, saves your
  settings, and hands changes to each addon's Lua callbacks.
- **The menu** is generated automatically from the manifests with ImGui. Addon
  authors write zero UI code.

> **Status: scaffold.** The engine-independent core and the tooling build and
> pass tests. The UE4SS runtime and in-game behaviour have **not** been tested
> against the game yet. Every assumption about the game or UE4SS is tagged
> `VERIFY` or `GUESS` in the code. See [docs/roadmap.md](docs/roadmap.md).

## Layout

| Path | What it is |
| --- | --- |
| `core/` | Engine-independent C++ library: manifest parser, parameter store, addon discovery. Builds anywhere, has unit tests. |
| `runtime/` | UE4SS C++ mod (`main.dll`) + Lua host script. Windows only. |
| `runtime/src/menu.cpp` | ImGui menu built from manifests. |
| `sdk/schema/addon.schema.json` | JSON Schema for `addon.json` (editor autocomplete + validation). |
| `sdk/lua/addon_api.lua` | Type annotations for the `Addon` Lua API. |
| `addons/example-tyre-grip/` | Example addon using every parameter type. |
| `tools/maf.py` | CLI: `validate`, `new`, `package`, `install`. |
| `docs/` | Guides for players, addon authors and framework developers. |

## Quick start

```sh
# Core library + tests (any OS)
cmake -S . -B build && cmake --build build && ctest --test-dir build

# Tools + their tests
pip install jsonschema pytest
python tools/maf.py validate addons
python -m pytest tests

# Make your own addon
python tools/maf.py new my-first-addon
```

Building the runtime on Windows: [docs/building.md](docs/building.md).
Writing an addon: [docs/writing-an-addon.md](docs/writing-an-addon.md).

## Scope

This targets **offline / single-player** play. Do not use runtime mods in
online races.
