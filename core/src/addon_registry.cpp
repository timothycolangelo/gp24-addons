#include "maf/addon_registry.hpp"

#include <algorithm>
#include <map>

namespace maf {

DiscoveryResult discover_addons(const std::filesystem::path& addons_dir) {
    DiscoveryResult result;
    std::error_code ec;
    if (!std::filesystem::is_directory(addons_dir, ec)) return result;

    std::vector<std::filesystem::path> folders;
    for (const auto& entry : std::filesystem::directory_iterator(addons_dir, ec))
        if (entry.is_directory() && std::filesystem::exists(entry.path() / "addon.json"))
            folders.push_back(entry.path());
    std::sort(folders.begin(), folders.end());

    std::map<std::string, std::filesystem::path> seen;
    for (const auto& folder : folders) {
        auto parsed = load_manifest(folder);
        if (!parsed.ok()) {
            result.failed.push_back({folder, parsed.errors});
            continue;
        }
        auto& m = *parsed.manifest;
        if (auto it = seen.find(m.id); it != seen.end()) {
            result.failed.push_back(
                {folder, {"duplicate addon id '" + m.id + "' (also in " + it->second.string() + ")"}});
            continue;
        }
        seen[m.id] = folder;
        result.addons.push_back(std::move(m));
    }
    std::sort(result.addons.begin(), result.addons.end(),
              [](const Manifest& a, const Manifest& b) { return a.id < b.id; });
    return result;
}

}  // namespace maf
