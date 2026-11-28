#pragma once
// Holds the current value of every addon parameter, validates and clamps writes,
// notifies listeners, and persists user values to a JSON config file.

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "maf/manifest.hpp"

namespace maf {

class ParameterStore {
public:
    using Listener = std::function<void(const std::string& addon_id,
                                        const std::string& param_id,
                                        const ParamValue& value)>;

    // Registers an addon's parameters at their default values.
    void register_addon(const Manifest& manifest);

    bool has(const std::string& addon_id, const std::string& param_id) const;
    const ParamValue* get(const std::string& addon_id, const std::string& param_id) const;
    const ParameterDef* definition(const std::string& addon_id, const std::string& param_id) const;

    // Coerces and clamps the value to the parameter's definition.
    // Returns false (and changes nothing) if the parameter is unknown or the value
    // cannot be converted to the declared type.
    bool set(const std::string& addon_id, const std::string& param_id, ParamValue value);

    void reset_to_default(const std::string& addon_id, const std::string& param_id);
    void reset_addon(const std::string& addon_id);

    // Returns a listener id usable with remove_listener.
    int add_listener(Listener listener);
    void remove_listener(int id);

    // Only values that differ from defaults are written. Unknown keys in the
    // file are ignored on load, so removing a parameter never breaks a config.
    bool save(const std::filesystem::path& file) const;
    bool load(const std::filesystem::path& file);

    std::vector<std::string> addon_ids() const;

private:
    struct Entry {
        ParameterDef def;
        ParamValue value;
    };
    std::map<std::string, std::map<std::string, Entry>> addons_;
    std::vector<std::string> order_;  // addon registration order, for the menu
    std::map<int, Listener> listeners_;
    int next_listener_ = 1;

    void notify(const std::string& addon_id, const std::string& param_id, const ParamValue& v);
};

// Converts and clamps `value` to match `def`. Returns false if not convertible.
bool coerce_value(const ParameterDef& def, ParamValue& value);

}  // namespace maf
