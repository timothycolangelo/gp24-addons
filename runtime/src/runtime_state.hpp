#pragma once
// Shared state of the runtime, guarded by a mutex because three threads touch it:
// the menu (ImGui render thread), the Lua game thread, and UE4SS's update tick.

#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "maf/addon_registry.hpp"
#include "maf/parameter_store.hpp"

namespace maf::runtime {

struct Change {
    std::string addon_id;
    std::string param_id;
    ParamValue value;
};

class RuntimeState {
public:
    static RuntimeState& get();

    // Paths are relative to the AddonFramework mod folder inside UE4SS's Mods dir.
    void initialize(const std::filesystem::path& mod_dir);

    std::mutex& mutex() { return mutex_; }
    ParameterStore& store() { return store_; }               // lock mutex() first
    const DiscoveryResult& discovery() const { return discovery_; }

    // Changes made in the menu are queued here and drained by the Lua host on
    // the game thread, so addon callbacks never run on the render thread.
    std::vector<Change> drain_changes();

    void save_config();
    void mark_dirty() { dirty_ = true; }
    void save_if_dirty();

    std::filesystem::path addons_dir() const { return mod_dir_ / "addons"; }
    std::filesystem::path config_file() const { return mod_dir_ / "config" / "settings.json"; }

private:
    std::mutex mutex_;
    ParameterStore store_;
    DiscoveryResult discovery_;
    std::deque<Change> pending_;
    std::filesystem::path mod_dir_;
    bool dirty_ = false;
};

}  // namespace maf::runtime
