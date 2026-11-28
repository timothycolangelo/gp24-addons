# Writing an addon

## 1. Create it

```sh
python tools/maf.py new rider-camera-shake --name "Rider Camera Shake"
```

This makes `addons/rider-camera-shake/` with `addon.json` and `scripts/main.lua`.
The folder name must match the `id`.

## 2. Declare parameters in `addon.json`

Each parameter becomes a control in the menu. Values are validated and clamped
before your script sees them, so you never get a value outside what you declared.

| `type` | Menu control | Extra fields |
| --- | --- | --- |
| `bool` | checkbox | |
| `int` | slider if `min` and `max` are set, otherwise a number box | `min`, `max`, `step` |
| `float` | slider if `min` and `max` are set, otherwise a number box | `min`, `max`, `step` |
| `enum` | dropdown | `options` (required) |
| `text` | text box (applies on Enter) | |

Every parameter needs `id`, `type` and `default`. Optional: `label`,
`description` (tooltip), `category` (groups controls under a heading).
The full reference is [manifest-reference.md](manifest-reference.md).

## 3. React to changes in Lua

Your script gets an `Addon` table ([sdk/lua/addon_api.lua](../sdk/lua/addon_api.lua)):

```lua
Addon.on_change("shake_strength", function(value)
    Addon.log("strength is now " .. value)
end)

local current = Addon.get("shake_strength")
```

- Callbacks run on the game thread, so it is safe to touch UObjects in them.
- All UE4SS Lua globals (`FindFirstOf`, `FindAllOf`, `RegisterHook`, ...) are available.
- Each addon has its own global environment, so your globals never clash with another addon's.
- `Addon.set(...)` from your own script also triggers your `on_change` callbacks.

## 4. Find the game objects to change

The framework gives you parameters; finding *what* to change in the game is up
to you. Use UE4SS's Live View and object dumper to find classes and properties,
then use them from Lua. The example addon's class names are placeholders.

## 5. Validate, package, install

```sh
python tools/maf.py validate addons/rider-camera-shake
python tools/maf.py package  addons/rider-camera-shake          # -> dist/rider-camera-shake-0.1.0.zip
python tools/maf.py install  addons/rider-camera-shake --game "C:/Program Files (x86)/Steam/steamapps/common/MotoGP24"
```

Settings users change are saved in `Mods/AddonFramework/config/settings.json`.
Only values that differ from your defaults are stored, so changing a default in
a new version reaches users who never touched it.
