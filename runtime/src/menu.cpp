// Builds the settings menu automatically from each addon's declared parameters.
//
// Milestone 1 renders this inside UE4SS's own GUI window as an "Addons" tab.
// Milestone 2 calls the same render_addon_menu() from an in-game overlay
// (DX11/DX12 Present hook), so this file does not change between the two.

#include "menu.hpp"

#include <imgui.h>

#include <cstdio>
#include <map>
#include <string>

#include "runtime_state.hpp"

namespace maf::runtime {

namespace {

void help_marker(const std::string& text) {
    if (text.empty()) return;
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", text.c_str());
}

void draw_parameter(ParameterStore& store, const std::string& addon_id, const ParameterDef& def) {
    const ParamValue* current = store.get(addon_id, def.id);
    if (!current) return;
    ImGui::PushID(def.id.c_str());
    const char* label = def.label.c_str();

    switch (def.type) {
        case ParamType::Bool: {
            bool v = std::get<bool>(*current);
            if (ImGui::Checkbox(label, &v)) store.set(addon_id, def.id, v);
            break;
        }
        case ParamType::Int: {
            int v = static_cast<int>(std::get<std::int64_t>(*current));
            bool changed = (def.min && def.max)
                ? ImGui::SliderInt(label, &v, static_cast<int>(*def.min), static_cast<int>(*def.max))
                : ImGui::InputInt(label, &v, static_cast<int>(def.step.value_or(1)));
            if (changed) store.set(addon_id, def.id, std::int64_t{v});
            break;
        }
        case ParamType::Float: {
            float v = static_cast<float>(std::get<double>(*current));
            bool changed = (def.min && def.max)
                ? ImGui::SliderFloat(label, &v, static_cast<float>(*def.min), static_cast<float>(*def.max), "%.3f")
                : ImGui::InputFloat(label, &v, static_cast<float>(def.step.value_or(0.1)));
            if (changed) store.set(addon_id, def.id, static_cast<double>(v));
            break;
        }
        case ParamType::Enum: {
            const auto& sel = std::get<std::string>(*current);
            if (ImGui::BeginCombo(label, sel.c_str())) {
                for (std::size_t i = 0; i < def.options.size(); ++i) {
                    bool selected = def.options[i] == sel;
                    if (ImGui::Selectable(def.options[i].c_str(), selected))
                        store.set(addon_id, def.id, def.options[i]);
                    if (selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            break;
        }
        case ParamType::Text: {
            char buf[256];
            const auto& s = std::get<std::string>(*current);
            std::snprintf(buf, sizeof(buf), "%s", s.c_str());
            if (ImGui::InputText(label, buf, sizeof(buf), ImGuiInputTextFlags_EnterReturnsTrue))
                store.set(addon_id, def.id, std::string(buf));
            break;
        }
    }
    help_marker(def.description);

    if (ImGui::BeginPopupContextItem("ctx")) {
        if (ImGui::MenuItem("Reset to default")) store.reset_to_default(addon_id, def.id);
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

}  // namespace

void render_addon_menu() {
    auto& state = RuntimeState::get();
    std::lock_guard lock(state.mutex());
    auto& store = state.store();
    const auto& discovery = state.discovery();

    if (discovery.addons.empty()) {
        ImGui::TextWrapped("No addons found in %s", state.addons_dir().string().c_str());
    }

    for (const auto& manifest : discovery.addons) {
        std::string header = manifest.name + "  v" + manifest.version + "###" + manifest.id;
        if (!ImGui::CollapsingHeader(header.c_str())) continue;
        ImGui::PushID(manifest.id.c_str());
        if (!manifest.description.empty()) ImGui::TextWrapped("%s", manifest.description.c_str());
        if (!manifest.author.empty()) ImGui::TextDisabled("by %s", manifest.author.c_str());

        // Group by category, keeping declaration order inside each group.
        std::map<std::string, std::vector<const ParameterDef*>> groups;
        for (const auto& def : manifest.parameters) groups[def.category].push_back(&def);
        for (const auto& [category, defs] : groups) {
            if (!category.empty()) ImGui::SeparatorText(category.c_str());
            for (const auto* def : defs) draw_parameter(store, manifest.id, *def);
        }
        if (ImGui::Button("Reset all")) store.reset_addon(manifest.id);
        ImGui::PopID();
    }

    if (!discovery.failed.empty() && ImGui::CollapsingHeader("Addons that failed to load")) {
        for (const auto& f : discovery.failed) {
            ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", f.folder.filename().string().c_str());
            for (const auto& e : f.errors) ImGui::BulletText("%s", e.c_str());
        }
    }
}

}  // namespace maf::runtime
