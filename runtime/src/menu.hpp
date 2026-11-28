#pragma once

namespace maf::runtime {

// Draws all addons and their parameters with ImGui. Must be called inside an
// active ImGui frame (UE4SS GUI tab now, in-game overlay later).
void render_addon_menu();

}  // namespace maf::runtime
