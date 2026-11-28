// Minimal self-contained test runner so the core builds with no test framework.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include "maf/addon_registry.hpp"
#include "maf/manifest.hpp"
#include "maf/parameter_store.hpp"

namespace fs = std::filesystem;
using namespace maf;

static int g_failures = 0;
static std::vector<std::pair<const char*, std::function<void()>>>& tests() {
    static std::vector<std::pair<const char*, std::function<void()>>> t;
    return t;
}
struct Reg { Reg(const char* n, std::function<void()> f) { tests().emplace_back(n, std::move(f)); } };
#define TEST(name) static void name(); static Reg reg_##name(#name, name); static void name()
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

static const char* kValid = R"({
  "id": "demo", "name": "Demo", "version": "1.2.3", "game": "motogp24",
  "parameters": [
    {"id": "on", "type": "bool", "default": true},
    {"id": "gain", "type": "float", "default": 1.0, "min": 0.5, "max": 2.0},
    {"id": "laps", "type": "int", "default": 2, "min": 0, "max": 5},
    {"id": "mode", "type": "enum", "options": ["a", "b"], "default": "a"},
    {"id": "tag", "type": "text", "default": "x"}
  ]
})";

static Manifest valid_manifest() {
    auto r = parse_manifest(kValid);
    if (!r.ok()) for (auto& e : r.errors) std::printf("  unexpected error: %s\n", e.c_str());
    return *r.manifest;
}

TEST(parses_valid_manifest) {
    auto r = parse_manifest(kValid);
    CHECK(r.ok());
    CHECK(r.manifest->parameters.size() == 5);
    CHECK(r.manifest->entry == "scripts/main.lua");
    CHECK(r.manifest->parameters[1].type == ParamType::Float);
}

TEST(rejects_bad_json) {
    CHECK(!parse_manifest("{ nope").ok());
}

TEST(rejects_wrong_game_and_bad_ids) {
    auto r = parse_manifest(R"({"id":"Bad ID","name":"x","version":"1","game":"motogp23"})");
    CHECK(!r.ok());
    CHECK(r.errors.size() >= 3);
}

TEST(rejects_default_out_of_range_and_bad_enum) {
    auto r = parse_manifest(R"({"id":"ab","name":"x","version":"1.0.0","game":"motogp24","parameters":[
        {"id":"g","type":"float","default":9,"min":0,"max":1},
        {"id":"m","type":"enum","options":["a"],"default":"z"},
        {"id":"g","type":"bool","default":true}]})");
    CHECK(!r.ok());
    CHECK(r.errors.size() == 3);
}

TEST(rejects_future_api_and_escaping_entry) {
    auto r = parse_manifest(R"({"id":"ab","name":"x","version":"1.0.0","game":"motogp24",
        "api_version": 99, "entry": "../evil.lua"})");
    CHECK(r.errors.size() == 2);
}

TEST(store_clamps_and_coerces) {
    ParameterStore s;
    s.register_addon(valid_manifest());
    CHECK(s.set("demo", "gain", 5.0));
    CHECK(std::get<double>(*s.get("demo", "gain")) == 2.0);
    CHECK(s.set("demo", "laps", 3.6));  // float -> rounded int
    CHECK(std::get<std::int64_t>(*s.get("demo", "laps")) == 4);
    CHECK(s.set("demo", "mode", std::int64_t{1}));  // enum by index
    CHECK(std::get<std::string>(*s.get("demo", "mode")) == "b");
    CHECK(!s.set("demo", "mode", std::string("zzz")));
    CHECK(!s.set("demo", "tag", 1.0));
    CHECK(!s.set("demo", "gain", std::nan("")));
    CHECK(!s.set("demo", "missing", true));
    CHECK(!s.set("nope", "gain", 1.0));
}

TEST(store_notifies_only_on_change) {
    ParameterStore s;
    s.register_addon(valid_manifest());
    int calls = 0;
    int id = s.add_listener([&](auto&, auto& p, auto&) { if (p == "gain") ++calls; });
    s.set("demo", "gain", 1.5);
    s.set("demo", "gain", 1.5);
    CHECK(calls == 1);
    s.remove_listener(id);
    s.set("demo", "gain", 1.6);
    CHECK(calls == 1);
}

TEST(store_save_load_roundtrip) {
    auto dir = fs::temp_directory_path() / "maf_test_cfg";
    fs::remove_all(dir);
    auto file = dir / "settings.json";
    {
        ParameterStore s;
        s.register_addon(valid_manifest());
        s.set("demo", "gain", 1.25);
        s.set("demo", "on", false);
        CHECK(s.save(file));
    }
    ParameterStore s2;
    s2.register_addon(valid_manifest());
    CHECK(s2.load(file));
    CHECK(std::get<double>(*s2.get("demo", "gain")) == 1.25);
    CHECK(std::get<bool>(*s2.get("demo", "on")) == false);
    CHECK(std::get<std::int64_t>(*s2.get("demo", "laps")) == 2);  // untouched default
    s2.reset_addon("demo");
    CHECK(std::get<double>(*s2.get("demo", "gain")) == 1.0);
    fs::remove_all(dir);
}

TEST(discovery_reports_bad_and_duplicate_addons) {
    auto dir = fs::temp_directory_path() / "maf_test_addons";
    fs::remove_all(dir);
    auto write = [&](const std::string& folder, const std::string& json, bool with_entry) {
        fs::create_directories(dir / folder / "scripts");
        std::ofstream(dir / folder / "addon.json") << json;
        if (with_entry) std::ofstream(dir / folder / "scripts" / "main.lua") << "-- ok";
    };
    write("a", kValid, true);
    write("b", kValid, true);  // duplicate id
    write("c", R"({"id":"cc","name":"c","version":"1.0.0","game":"motogp24"})", false);  // no entry file
    fs::create_directories(dir / "not-an-addon");
    auto r = discover_addons(dir);
    CHECK(r.addons.size() == 1);
    CHECK(r.failed.size() == 2);
    fs::remove_all(dir);
}

TEST(example_addon_is_valid) {
    auto r = load_manifest(fs::path(MAF_REPO_ROOT) / "addons" / "example-tyre-grip");
    for (auto& e : r.errors) std::printf("  error: %s\n", e.c_str());
    CHECK(r.ok());
}

int main() {
    for (auto& [name, fn] : tests()) {
        int before = g_failures;
        fn();
        std::printf("%s %s\n", g_failures == before ? "PASS" : "FAIL", name);
    }
    std::printf("%zu tests, %d failed checks\n", tests().size(), g_failures);
    return g_failures == 0 ? 0 : 1;
}
