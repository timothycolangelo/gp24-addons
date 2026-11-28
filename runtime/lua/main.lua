-- AddonFramework Lua host. Installed as Mods/AddonFramework/Scripts/main.lua.
--
-- The C++ side registers MAF_* functions before this runs (on_lua_start). This
-- host loads every addon's entry script in its own environment, gives it an
-- `Addon` table bound to that addon, and dispatches menu changes to the
-- addon's on_change callbacks on the game thread.

local POLL_MS = 100

local hosts = {}   -- addon_id -> { listeners = { [param_id] = {fn, ...} } }

local function log(msg)
    print("[AddonFramework] " .. msg .. "\n")
end

local function make_api(addon_id, root)
    local host = { listeners = {} }
    hosts[addon_id] = host

    local api = {}
    api.id = addon_id
    api.root = root

    function api.get(param_id)
        return MAF_Get(addon_id, param_id)
    end

    function api.set(param_id, value)
        return MAF_Set(addon_id, param_id, value)
    end

    function api.on_change(param_id, fn)
        host.listeners[param_id] = host.listeners[param_id] or {}
        table.insert(host.listeners[param_id], fn)
    end

    function api.log(msg)
        print("[" .. addon_id .. "] " .. tostring(msg) .. "\n")
    end

    return api
end

local function load_addon(info)
    local path = info.root .. "/" .. info.entry
    -- Each addon gets its own environment so globals don't collide; UE4SS
    -- globals (FindFirstOf, RegisterHook, ...) are still reachable via _G.
    local env = setmetatable({ Addon = make_api(info.id, info.root) }, { __index = _G })
    local chunk, err = loadfile(path, "t", env)
    if not chunk then
        log("failed to load " .. info.id .. ": " .. tostring(err))
        return
    end
    local ok, run_err = pcall(chunk)
    if not ok then
        log("error starting " .. info.id .. ": " .. tostring(run_err))
        return
    end
    log("started " .. info.name .. " (" .. info.id .. ")")
end

local function dispatch_changes()
    local changes = MAF_DrainChanges()
    for _, c in ipairs(changes) do
        local host = hosts[c.addon]
        local fns = host and host.listeners[c.param]
        if fns then
            for _, fn in ipairs(fns) do
                local ok, err = pcall(fn, c.value)
                if not ok then log(c.addon .. "." .. c.param .. " callback error: " .. tostring(err)) end
            end
        end
    end
end

for _, info in ipairs(MAF_ListAddons()) do
    load_addon(info)
end

-- VERIFY: LoopInGameThreadWithDelay exists in recent UE4SS 3.x. On older
-- builds, use LoopAsync(POLL_MS, function() ExecuteInGameThread(dispatch_changes) return false end).
if LoopInGameThreadWithDelay then
    LoopInGameThreadWithDelay(POLL_MS, dispatch_changes)
else
    LoopAsync(POLL_MS, function()
        ExecuteInGameThread(dispatch_changes)
        return false
    end)
end

log("host ready, API v" .. tostring(MAF_API_VERSION))
