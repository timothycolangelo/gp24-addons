#pragma once
// Addon manifest model and parser. Engine-independent: no UE4SS or Windows headers,
// so it builds and tests on any platform.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace maf {

// Bumped when the addon API or manifest format changes incompatibly.
inline constexpr int kApiVersion = 1;

enum class ParamType { Bool, Int, Float, Enum, Text };

using ParamValue = std::variant<bool, std::int64_t, double, std::string>;

struct ParameterDef {
    std::string id;           // unique inside the addon, [a-z0-9_]+
    std::string label;        // shown in the menu
    std::string description;  // tooltip
    std::string category;     // optional grouping in the menu
    ParamType type = ParamType::Float;
    ParamValue default_value;
    std::optional<double> min;   // Int / Float
    std::optional<double> max;   // Int / Float
    std::optional<double> step;  // Int / Float slider step
    std::vector<std::string> options;  // Enum choices
};

struct Manifest {
    std::string id;           // globally unique, e.g. "example-tyre-grip"
    std::string name;
    std::string version;      // semver
    std::string author;
    std::string description;
    std::string game;         // must be "motogp24"
    int api_version = kApiVersion;
    std::string entry = "scripts/main.lua";  // relative to addon folder
    std::vector<ParameterDef> parameters;
    std::filesystem::path root;  // folder the manifest was loaded from
};

struct ParseResult {
    std::optional<Manifest> manifest;
    std::vector<std::string> errors;
    bool ok() const { return manifest.has_value() && errors.empty(); }
};

ParseResult parse_manifest(const std::string& json_text);
ParseResult load_manifest(const std::filesystem::path& addon_dir);

const char* to_string(ParamType t);
std::optional<ParamType> param_type_from_string(const std::string& s);

}  // namespace maf
