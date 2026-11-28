#include "maf/parameter_store.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

#include <nlohmann/json.hpp>

namespace maf {

using nlohmann::json;

bool coerce_value(const ParameterDef& def, ParamValue& value) {
    auto clamp = [&](double v) {
        if (def.min) v = std::max(v, *def.min);
        if (def.max) v = std::min(v, *def.max);
        return v;
    };
    switch (def.type) {
        case ParamType::Bool:
            if (auto* i = std::get_if<std::int64_t>(&value)) { value = (*i != 0); return true; }
            return std::holds_alternative<bool>(value);
        case ParamType::Int: {
            double v;
            if (auto* i = std::get_if<std::int64_t>(&value)) v = static_cast<double>(*i);
            else if (auto* d = std::get_if<double>(&value)) {
                if (!std::isfinite(*d)) return false;
                v = std::round(*d);
            } else return false;
            value = static_cast<std::int64_t>(clamp(v));
            return true;
        }
        case ParamType::Float: {
            double v;
            if (auto* d = std::get_if<double>(&value)) v = *d;
            else if (auto* i = std::get_if<std::int64_t>(&value)) v = static_cast<double>(*i);
            else return false;
            if (!std::isfinite(v)) return false;
            value = clamp(v);
            return true;
        }
        case ParamType::Enum: {
            auto* s = std::get_if<std::string>(&value);
            if (s) return std::find(def.options.begin(), def.options.end(), *s) != def.options.end();
            // Allow selecting by index, which is what an ImGui combo produces.
            if (auto* i = std::get_if<std::int64_t>(&value)) {
                if (*i < 0 || static_cast<std::size_t>(*i) >= def.options.size()) return false;
                value = def.options[static_cast<std::size_t>(*i)];
                return true;
            }
            return false;
        }
        case ParamType::Text:
            return std::holds_alternative<std::string>(value);
    }
    return false;
}

void ParameterStore::register_addon(const Manifest& manifest) {
    auto& params = addons_[manifest.id];
    if (std::find(order_.begin(), order_.end(), manifest.id) == order_.end())
        order_.push_back(manifest.id);
    params.clear();
    for (const auto& def : manifest.parameters) params[def.id] = Entry{def, def.default_value};
}

bool ParameterStore::has(const std::string& a, const std::string& p) const {
    return definition(a, p) != nullptr;
}

const ParamValue* ParameterStore::get(const std::string& a, const std::string& p) const {
    auto ai = addons_.find(a);
    if (ai == addons_.end()) return nullptr;
    auto pi = ai->second.find(p);
    return pi == ai->second.end() ? nullptr : &pi->second.value;
}

const ParameterDef* ParameterStore::definition(const std::string& a, const std::string& p) const {
    auto ai = addons_.find(a);
    if (ai == addons_.end()) return nullptr;
    auto pi = ai->second.find(p);
    return pi == ai->second.end() ? nullptr : &pi->second.def;
}

bool ParameterStore::set(const std::string& a, const std::string& p, ParamValue value) {
    auto ai = addons_.find(a);
    if (ai == addons_.end()) return false;
    auto pi = ai->second.find(p);
    if (pi == ai->second.end()) return false;
    if (!coerce_value(pi->second.def, value)) return false;
    if (pi->second.value == value) return true;
    pi->second.value = std::move(value);
    notify(a, p, pi->second.value);
    return true;
}

void ParameterStore::reset_to_default(const std::string& a, const std::string& p) {
    if (auto* def = definition(a, p)) set(a, p, def->default_value);
}

void ParameterStore::reset_addon(const std::string& a) {
    auto ai = addons_.find(a);
    if (ai == addons_.end()) return;
    for (auto& [id, entry] : ai->second) set(a, id, entry.def.default_value);
}

int ParameterStore::add_listener(Listener l) {
    int id = next_listener_++;
    listeners_[id] = std::move(l);
    return id;
}

void ParameterStore::remove_listener(int id) { listeners_.erase(id); }

void ParameterStore::notify(const std::string& a, const std::string& p, const ParamValue& v) {
    // Copy so listeners may add/remove listeners while being called.
    auto snapshot = listeners_;
    for (auto& [id, l] : snapshot) l(a, p, v);
}

std::vector<std::string> ParameterStore::addon_ids() const { return order_; }

namespace {
json to_json(const ParamValue& v) {
    return std::visit([](const auto& x) { return json(x); }, v);
}

std::optional<ParamValue> from_json(const json& j) {
    if (j.is_boolean()) return ParamValue{j.get<bool>()};
    if (j.is_number_integer()) return ParamValue{j.get<std::int64_t>()};
    if (j.is_number()) return ParamValue{j.get<double>()};
    if (j.is_string()) return ParamValue{j.get<std::string>()};
    return std::nullopt;
}
}  // namespace

bool ParameterStore::save(const std::filesystem::path& file) const {
    json root = json::object();
    root["format"] = 1;
    json addons = json::object();
    for (const auto& [aid, params] : addons_) {
        json values = json::object();
        for (const auto& [pid, e] : params)
            if (!(e.value == e.def.default_value)) values[pid] = to_json(e.value);
        if (!values.empty()) addons[aid] = values;
    }
    root["addons"] = addons;

    std::error_code ec;
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), ec);
    // Write to a temp file then rename, so a crash mid-write never corrupts the config.
    auto tmp = file;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << root.dump(2) << '\n';
        if (!out) return false;
    }
    std::filesystem::rename(tmp, file, ec);
    return !ec;
}

bool ParameterStore::load(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    json root = json::parse(in, nullptr, false, true);
    if (root.is_discarded() || !root.contains("addons") || !root["addons"].is_object()) return false;
    for (const auto& [aid, values] : root["addons"].items()) {
        if (!values.is_object()) continue;
        for (const auto& [pid, v] : values.items()) {
            if (auto pv = from_json(v)) set(aid, pid, *pv);  // unknown ids are ignored by set()
        }
    }
    return true;
}

}  // namespace maf
