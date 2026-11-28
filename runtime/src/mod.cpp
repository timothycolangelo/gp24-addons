// UE4SS C++ mod entry point for the MotoGP 24 Addon Framework.
//
// VERIFY: written against the RE-UE4SS 3.x C++ mod API (CppUserModBase,
// register_tab, on_lua_start, LuaMadeSimple). Signatures have shifted between
// UE4SS releases; check them against the UE4SS version pinned in
// docs/building.md before the first Windows build.

#include <Mod/CppUserModBase.hpp>
#include <LuaMadeSimple/LuaMadeSimple.hpp>
#include <DynamicOutput/DynamicOutput.hpp>
#include <UE4SSProgram.hpp>

#include <chrono>
#include <filesystem>

#include "maf/manifest.hpp"
#include "menu.hpp"
#include "runtime_state.hpp"

using namespace RC;
using maf::ParamValue;
using maf::runtime::RuntimeState;

namespace {

void push_value(const LuaMadeSimple::Lua& lua, const ParamValue& v) {
    std::visit([&](const auto& x) {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, bool>) lua.set_bool(x);
        else if constexpr (std::is_same_v<T, std::int64_t>) lua.set_integer(x);
        else if constexpr (std::is_same_v<T, double>) lua.set_number(x);
        else lua.set_string(x);
    }, v);
}

// Lua: MAF_Get(addon_id, param_id) -> value | nil
int lua_get(const LuaMadeSimple::Lua& lua) {
    std::string addon(lua.get_string());
    std::string param(lua.get_string());
    auto& state = RuntimeState::get();
    std::lock_guard lock(state.mutex());
    if (auto* v = state.store().get(addon, param)) push_value(lua, *v);
    else lua.set_nil();
    return 1;
}

// Lua: MAF_Set(addon_id, param_id, value) -> bool
int lua_set(const LuaMadeSimple::Lua& lua) {
    std::string addon(lua.get_string());
    std::string param(lua.get_string());
    ParamValue value;
    if (lua.is_bool()) value = lua.get_bool();
    else if (lua.is_integer()) value = static_cast<std::int64_t>(lua.get_integer());
    else if (lua.is_number()) value = lua.get_number();
    else if (lua.is_string()) value = std::string(lua.get_string());
    else { lua.set_bool(false); return 1; }
    auto& state = RuntimeState::get();
    std::lock_guard lock(state.mutex());
    lua.set_bool(state.store().set(addon, param, std::move(value)));
    return 1;
}

// Lua: MAF_DrainChanges() -> { {addon=, param=, value=}, ... }
int lua_drain_changes(const LuaMadeSimple::Lua& lua) {
    auto changes = RuntimeState::get().drain_changes();
    auto table = lua.prepare_new_table();
    int i = 1;
    for (const auto& c : changes) {
        table.add_key(i++);
        auto entry = lua.prepare_new_table();
        entry.add_pair("addon", c.addon_id.c_str());
        entry.add_pair("param", c.param_id.c_str());
        entry.add_key("value");
        push_value(lua, c.value);
        entry.fuse_pair();
        entry.make_local();
        table.fuse_pair();
    }
    table.make_local();
    return 1;
}

// Lua: MAF_ListAddons() -> { {id=, name=, root=, entry=}, ... } (only ones that loaded)
int lua_list_addons(const LuaMadeSimple::Lua& lua) {
    auto& state = RuntimeState::get();
    std::lock_guard lock(state.mutex());
    auto table = lua.prepare_new_table();
    int i = 1;
    for (const auto& m : state.discovery().addons) {
        table.add_key(i++);
        auto entry = lua.prepare_new_table();
        entry.add_pair("id", m.id.c_str());
        entry.add_pair("name", m.name.c_str());
        entry.add_pair("root", m.root.string().c_str());
        entry.add_pair("entry", m.entry.c_str());
        entry.make_local();
        table.fuse_pair();
    }
    table.make_local();
    return 1;
}

}  // namespace

class AddonFrameworkMod : public CppUserModBase {
public:
    AddonFrameworkMod() {
        ModName = STR("AddonFramework");
        ModVersion = STR("0.1.0");
        ModDescription = STR("Loads user addons for MotoGP 24 and exposes their parameters in a menu.");
        ModAuthors = STR("Colangelo Designs");

        register_tab(STR("Addons"), [](CppUserModBase*) { maf::runtime::render_addon_menu(); });
    }

    auto on_unreal_init() -> void override {
        // VERIFY: confirm this resolves to <Game>/Binaries/Win64/ue4ss/Mods on MotoGP 24.
        auto mods_dir = std::filesystem::path(UE4SSProgram::get_program().get_mods_directory());
        RuntimeState::get().initialize(mods_dir / "AddonFramework");
        const auto& d = RuntimeState::get().discovery();
        Output::send<LogLevel::Normal>(STR("[AddonFramework] {} addon(s) loaded, {} failed\n"),
                                       d.addons.size(), d.failed.size());
    }

    auto on_update() -> void override {
        // Debounced save so dragging a slider doesn't hammer the disk.
        auto now = std::chrono::steady_clock::now();
        if (now - last_save_ > std::chrono::seconds(2)) {
            RuntimeState::get().save_if_dirty();
            last_save_ = now;
        }
    }

    // Called when the Lua mod with our name (Mods/AddonFramework/Scripts/main.lua) starts.
    auto on_lua_start(LuaMadeSimple::Lua& lua, LuaMadeSimple::Lua&, LuaMadeSimple::Lua&,
                      std::vector<LuaMadeSimple::Lua*>&) -> void override {
        lua.register_function("MAF_Get", lua_get);
        lua.register_function("MAF_Set", lua_set);
        lua.register_function("MAF_DrainChanges", lua_drain_changes);
        lua.register_function("MAF_ListAddons", lua_list_addons);
        lua.set_integer(maf::kApiVersion);
        lua_setglobal(lua.get_lua_state(), "MAF_API_VERSION");
    }

    ~AddonFrameworkMod() override { RuntimeState::get().save_config(); }

private:
    std::chrono::steady_clock::time_point last_save_{};
};

#define MOD_EXPORT __declspec(dllexport)
extern "C" {
MOD_EXPORT CppUserModBase* start_mod() { return new AddonFrameworkMod(); }
MOD_EXPORT void uninstall_mod(CppUserModBase* mod) { delete mod; }
}
