-- Example addon for the MotoGP 24 Addon Framework.
--
-- The runtime loads this file inside UE4SS's Lua environment and provides a
-- global `Addon` table bound to this addon (see sdk/lua/addon_api.lua for the
-- full API with type annotations).
--
-- GUESS: the UObject class and property names below are placeholders. Dump the
-- game's objects with UE4SS (Live View or the object dumper) and replace them
-- with the real ones before expecting any in-game effect.

local TYRE_CLASS = "/Script/MotoGP.TyreComponent"   -- placeholder, verify in a dump
local GRIP_PROPERTY = "GripScale"                    -- placeholder, verify in a dump

local function log(msg)
    Addon.log(Addon.get("log_prefix") .. " " .. msg)
end

local function apply_grip()
    if not Addon.get("enabled") then return end
    local mult = Addon.get("grip_multiplier")
    local tyres = FindAllOf(TYRE_CLASS) -- UE4SS global
    if not tyres then
        log("no tyre objects found yet (are you on track?)")
        return
    end
    for _, tyre in ipairs(tyres) do
        if tyre:IsValid() then
            tyre[GRIP_PROPERTY] = mult
        end
    end
    log(string.format("applied grip x%.2f to %d tyre(s)", mult, #tyres))
end

-- Runs whenever the user changes a value in the in-game menu.
Addon.on_change("grip_multiplier", function(value)
    apply_grip()
end)

Addon.on_change("enabled", function(value)
    log(value and "enabled" or "disabled")
    if value then apply_grip() end
end)

Addon.on_change("compound_preset", function(value)
    log("compound preset is now " .. value)
end)

log("loaded, grip x" .. tostring(Addon.get("grip_multiplier")))
