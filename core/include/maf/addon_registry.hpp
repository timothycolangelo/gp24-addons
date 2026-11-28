#pragma once
// Discovers addon folders (each containing addon.json) and loads their manifests.

#include <filesystem>
#include <string>
#include <vector>

#include "maf/manifest.hpp"

namespace maf {

struct AddonLoadError {
    std::filesystem::path folder;
    std::vector<std::string> errors;
};

struct DiscoveryResult {
    std::vector<Manifest> addons;      // sorted by id
    std::vector<AddonLoadError> failed;
};

// Scans every direct subfolder of `addons_dir`. Folders without addon.json are
// skipped silently; folders with an invalid manifest or a duplicate id are
// reported in `failed`.
DiscoveryResult discover_addons(const std::filesystem::path& addons_dir);

}  // namespace maf
