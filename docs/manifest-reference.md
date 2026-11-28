# `addon.json` reference

Machine-readable version: [sdk/schema/addon.schema.json](../sdk/schema/addon.schema.json).
Add `"$schema": "../../sdk/schema/addon.schema.json"` to get autocomplete in VS Code.

## Top level

| Field | Required | Notes |
| --- | --- | --- |
| `id` | yes | Lowercase letters, digits, dashes; 2–64 chars. Unique across all addons. Must equal the folder name. |
| `name` | yes | Shown in the menu. |
| `version` | yes | Semver, e.g. `1.2.0`. |
| `game` | yes | Must be `"motogp24"`. |
| `author` | no | |
| `description` | no | Shown under the addon's heading. |
| `api_version` | no | Defaults to `1`. The runtime refuses addons that need a newer API than it has. |
| `entry` | no | Lua script path relative to the addon folder. Default `scripts/main.lua`. Cannot contain `..`. |
| `parameters` | no | Array of parameters (below). |

## Parameter

| Field | Required | Notes |
| --- | --- | --- |
| `id` | yes | `[a-z0-9_]`, unique within the addon. |
| `type` | yes | `bool`, `int`, `float`, `enum`, `text`. |
| `default` | yes | Must match the type, lie within `min`/`max`, and for `enum` be one of `options`. |
| `label` | no | Defaults to `id`. |
| `description` | no | Tooltip. |
| `category` | no | Groups parameters under a heading in the menu. |
| `min`, `max` | no | `int`/`float` only. Values are clamped. Both set gives a slider. |
| `step` | no | Step for number boxes. |
| `options` | `enum` only | Non-empty list of strings. |

## Validation rules

The same rules run in three places so they can't drift apart:
`core/src/manifest.cpp` (in game), `tools/maf.py` (CLI + CI), and the JSON Schema
(editor). If you change one, change all three and add a test.
