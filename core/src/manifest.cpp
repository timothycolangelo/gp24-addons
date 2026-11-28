#include "maf/manifest.hpp"

#include <algorithm>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>

namespace maf {

using nlohmann::json;

const char* to_string(ParamType t) {
    switch (t) {
        case ParamType::Bool: return "bool";
        case ParamType::Int: return "int";
        case ParamType::Float: return "float";
        case ParamType::Enum: return "enum";
        case ParamType::Text: return "text";
    }
    return "?";
}

std::optional<ParamType> param_type_from_string(const std::string& s) {
    if (s == "bool") return ParamType::Bool;
    if (s == "int") return ParamType::Int;
    if (s == "float") return ParamType::Float;
    if (s == "enum") return ParamType::Enum;
    if (s == "text") return ParamType::Text;
    return std::nullopt;
}

namespace {

const std::regex kAddonId("^[a-z0-9][a-z0-9-]{1,63}$");
const std::regex kParamId("^[a-z0-9_]{1,64}$");
const std::regex kSemver(R"(^\d+\.\d+\.\d+([-+][0-9A-Za-z.-]+)?$)");

std::string req_string(const json& j, const char* key, std::vector<std::string>& errors,
                       const std::string& ctx) {
    if (!j.contains(key) || !j[key].is_string()) {
        errors.push_back(ctx + "'" + key + "' is required and must be a string");
        return {};
    }
    return j[key].get<std::string>();
}

std::string opt_string(const json& j, const char* key) {
    return (j.contains(key) && j[key].is_string()) ? j[key].get<std::string>() : std::string{};
}

std::optional<double> opt_number(const json& j, const char* key) {
    if (j.contains(key) && j[key].is_number()) return j[key].get<double>();
    return std::nullopt;
}

std::optional<ParameterDef> parse_param(const json& p, std::size_t index,
                                        std::vector<std::string>& errors) {
    std::string ctx = "parameters[" + std::to_string(index) + "]: ";
    if (!p.is_object()) {
        errors.push_back(ctx + "must be an object");
        return std::nullopt;
    }
    ParameterDef def;
    def.id = req_string(p, "id", errors, ctx);
    if (!def.id.empty()) {
        ctx = "parameter '" + def.id + "': ";
        if (!std::regex_match(def.id, kParamId))
            errors.push_back(ctx + "id must match [a-z0-9_]{1,64}");
    }
    def.label = opt_string(p, "label");
    if (def.label.empty()) def.label = def.id;
    def.description = opt_string(p, "description");
    def.category = opt_string(p, "category");

    auto type = param_type_from_string(req_string(p, "type", errors, ctx));
    if (!type) {
        errors.push_back(ctx + "type must be one of bool, int, float, enum, text");
        return std::nullopt;
    }
    def.type = *type;
    def.min = opt_number(p, "min");
    def.max = opt_number(p, "max");
    def.step = opt_number(p, "step");
    if (def.min && def.max && *def.min > *def.max)
        errors.push_back(ctx + "min must be <= max");

    if (!p.contains("default")) {
        errors.push_back(ctx + "'default' is required");
        return std::nullopt;
    }
    const json& d = p["default"];
    switch (def.type) {
        case ParamType::Bool:
            if (!d.is_boolean()) errors.push_back(ctx + "default must be a boolean");
            else def.default_value = d.get<bool>();
            break;
        case ParamType::Int:
            if (!d.is_number_integer()) errors.push_back(ctx + "default must be an integer");
            else def.default_value = d.get<std::int64_t>();
            break;
        case ParamType::Float:
            if (!d.is_number()) errors.push_back(ctx + "default must be a number");
            else def.default_value = d.get<double>();
            break;
        case ParamType::Text:
            if (!d.is_string()) errors.push_back(ctx + "default must be a string");
            else def.default_value = d.get<std::string>();
            break;
        case ParamType::Enum: {
            if (!p.contains("options") || !p["options"].is_array() || p["options"].empty()) {
                errors.push_back(ctx + "enum needs a non-empty 'options' array");
                break;
            }
            for (const auto& o : p["options"]) {
                if (o.is_string()) def.options.push_back(o.get<std::string>());
                else errors.push_back(ctx + "options must be strings");
            }
            if (!d.is_string()) {
                errors.push_back(ctx + "default must be one of the options");
            } else {
                auto v = d.get<std::string>();
                if (std::find(def.options.begin(), def.options.end(), v) == def.options.end())
                    errors.push_back(ctx + "default '" + v + "' is not in options");
                def.default_value = v;
            }
            break;
        }
    }
    if ((def.type == ParamType::Int || def.type == ParamType::Float) && d.is_number()) {
        double v = d.get<double>();
        if ((def.min && v < *def.min) || (def.max && v > *def.max))
            errors.push_back(ctx + "default is outside [min, max]");
    }
    return def;
}

}  // namespace

ParseResult parse_manifest(const std::string& json_text) {
    ParseResult result;
    json j = json::parse(json_text, nullptr, /*allow_exceptions=*/false, /*ignore_comments=*/true);
    if (j.is_discarded()) {
        result.errors.push_back("addon.json is not valid JSON");
        return result;
    }
    if (!j.is_object()) {
        result.errors.push_back("addon.json must contain an object");
        return result;
    }
    auto& errors = result.errors;
    Manifest m;
    m.id = req_string(j, "id", errors, "");
    if (!m.id.empty() && !std::regex_match(m.id, kAddonId))
        errors.push_back("id must be lowercase letters, digits and dashes (2-64 chars)");
    m.name = req_string(j, "name", errors, "");
    m.version = req_string(j, "version", errors, "");
    if (!m.version.empty() && !std::regex_match(m.version, kSemver))
        errors.push_back("version must be semver, e.g. 1.0.0");
    m.author = opt_string(j, "author");
    m.description = opt_string(j, "description");
    m.game = req_string(j, "game", errors, "");
    if (!m.game.empty() && m.game != "motogp24")
        errors.push_back("game must be \"motogp24\"");
    if (j.contains("api_version")) {
        if (!j["api_version"].is_number_integer()) {
            errors.push_back("api_version must be an integer");
        } else {
            m.api_version = j["api_version"].get<int>();
            if (m.api_version > kApiVersion)
                errors.push_back("addon needs api_version " + std::to_string(m.api_version) +
                                 " but this runtime supports " + std::to_string(kApiVersion));
        }
    }
    if (j.contains("entry")) {
        if (!j["entry"].is_string()) errors.push_back("entry must be a string");
        else m.entry = j["entry"].get<std::string>();
    }
    if (m.entry.find("..") != std::string::npos)
        errors.push_back("entry must stay inside the addon folder");

    if (j.contains("parameters")) {
        if (!j["parameters"].is_array()) {
            errors.push_back("parameters must be an array");
        } else {
            std::set<std::string> seen;
            for (std::size_t i = 0; i < j["parameters"].size(); ++i) {
                auto def = parse_param(j["parameters"][i], i, errors);
                if (!def) continue;
                if (!seen.insert(def->id).second)
                    errors.push_back("duplicate parameter id '" + def->id + "'");
                m.parameters.push_back(std::move(*def));
            }
        }
    }
    result.manifest = std::move(m);
    return result;
}

ParseResult load_manifest(const std::filesystem::path& addon_dir) {
    std::ifstream in(addon_dir / "addon.json", std::ios::binary);
    if (!in) {
        ParseResult r;
        r.errors.push_back("cannot open " + (addon_dir / "addon.json").string());
        return r;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    auto result = parse_manifest(ss.str());
    if (result.manifest) {
        result.manifest->root = addon_dir;
        if (!std::filesystem::exists(addon_dir / result.manifest->entry))
            result.errors.push_back("entry file '" + result.manifest->entry + "' not found");
    }
    return result;
}

}  // namespace maf
