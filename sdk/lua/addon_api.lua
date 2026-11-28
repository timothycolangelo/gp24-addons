---@meta
-- Type annotations for the `Addon` table every addon script receives.
-- Not loaded at runtime: point your editor's Lua language server at this file
-- (see .luarc.json) for autocomplete and type checks.

---@alias AddonValue boolean|integer|number|string

---@class AddonApi
---@field id string    Your addon's id from addon.json
---@field root string  Absolute path of your addon folder
Addon = {}

--- Current value of one of your declared parameters (nil if the id is unknown).
---@param param_id string
---@return AddonValue|nil
function Addon.get(param_id) end

--- Sets a parameter, clamped/validated exactly like a menu edit.
--- Also fires your own on_change callbacks on the next tick.
---@param param_id string
---@param value AddonValue
---@return boolean ok false if the id is unknown or the value has the wrong type
function Addon.set(param_id, value) end

--- Runs `fn(new_value)` on the game thread whenever the parameter changes.
---@param param_id string
---@param fn fun(value: AddonValue)
function Addon.on_change(param_id, fn) end

--- Writes to the UE4SS console/log, prefixed with your addon id.
---@param msg any
function Addon.log(msg) end
