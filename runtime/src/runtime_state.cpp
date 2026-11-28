#include "runtime_state.hpp"

namespace maf::runtime {

RuntimeState& RuntimeState::get() {
    static RuntimeState instance;
    return instance;
}

void RuntimeState::initialize(const std::filesystem::path& mod_dir) {
    std::lock_guard lock(mutex_);
    mod_dir_ = mod_dir;
    discovery_ = discover_addons(addons_dir());
    for (const auto& manifest : discovery_.addons) store_.register_addon(manifest);
    store_.load(config_file());  // missing file is fine: defaults stay
    store_.add_listener([this](const std::string& a, const std::string& p, const ParamValue& v) {
        // Called with mutex_ already held by whoever called set().
        pending_.push_back({a, p, v});
        dirty_ = true;
    });
}

std::vector<Change> RuntimeState::drain_changes() {
    std::lock_guard lock(mutex_);
    std::vector<Change> out(pending_.begin(), pending_.end());
    pending_.clear();
    return out;
}

void RuntimeState::save_config() {
    std::lock_guard lock(mutex_);
    store_.save(config_file());
    dirty_ = false;
}

void RuntimeState::save_if_dirty() {
    std::lock_guard lock(mutex_);
    if (!dirty_) return;
    store_.save(config_file());
    dirty_ = false;
}

}  // namespace maf::runtime
