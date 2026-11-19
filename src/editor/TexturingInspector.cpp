//
//  TexturingInspector.cpp
//  Cucumber
//

#include "TexturingInspector.h"

#include "EditorManager.h"
#include "TextureLibrary.h"
#include "editing/LevelEditSession.h"

#include <imgui.h>

#include <cstdint>
#include <string>

namespace
{
    ImTextureID ToImGuiTexture(unsigned int handle)
    {
        return (ImTextureID)(intptr_t)handle;
    }

    std::string Label(const char* text, bool mixed)
    {
        return mixed ? std::string(text) + " *" : std::string(text);
    }
}

void TexturingInspector::draw(LevelEditSession& session, EditorManager& manager)
{
    bool textureLock = session.textureLock();
    if (ImGui::Checkbox("Lock textures when moving solids", &textureLock))
        session.setTextureLock(textureLock);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("On: texture moves together with the solid.\nOff: texture stays in place in the world.");

    const std::vector<FaceRef> targets = session.textureTargets();
    if (targets.empty())
    {
        ImGui::TextDisabled("Select a solid or faces to edit texturing.");
        return;
    }

    if (!ImGui::CollapsingHeader("Texturing", ImGuiTreeNodeFlags_DefaultOpen)) return;

    FaceTexturing::Summary summary;
    if (!FaceTexturing::Summarize(session, targets, summary)) return;

    if (!session.selectedFaces().empty())
        ImGui::Text("%d selected face(s)", summary.total);
    else
        ImGui::Text("All faces of %d solid(s) (%d)",
                    static_cast<int>(session.selectedSolids().size()), summary.total);
    ImGui::Separator();

    const bool allNoDraw = summary.noDrawCount == summary.total;
    bool noDraw = allNoDraw;
    const char* noDrawLabel = (summary.noDrawCount > 0 && !allNoDraw) ? "No draw (some)" : "No draw";
    if (ImGui::Checkbox(noDrawLabel, &noDraw))
        FaceTexturing::SetFlag(session, targets, FaceFlag::NoDraw, noDraw);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Face is not rendered, but still shapes the solid and its collision (clip, skip)");

    ImGui::Separator();

    LevelDocument& document = session.document();
    const std::string currentName = document.materials[summary.material];
    {
        const TextureLibrary::Info& info = TextureLibrary::Get().info(currentName);
        if (info.handle != 0) ImGui::Image(ToImGuiTexture(info.handle), ImVec2(64, 64));
        else                  ImGui::Dummy(ImVec2(64, 64));

        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextUnformatted(summary.mixedMaterial ? "(several materials)" : currentName.c_str());
        if (!summary.mixedMaterial)
        {
            if (info.found) ImGui::TextDisabled("%d x %d", info.width, info.height);
            else            ImGui::TextDisabled("file not found");
        }
        if (ImGui::Button("Browse textures...")) manager.showTextureBrowser();
        ImGui::EndGroup();
    }

    ImGui::Separator();

    glm::vec2 shift = summary.uv.shift;
    if (ImGui::DragFloat2(Label("Offset", summary.mixedShift).c_str(), &shift.x, 0.5f, 0.0f, 0.0f, "%.2f"))
        FaceTexturing::SetShift(session, targets, shift, "tex.shift");
    if (ImGui::IsItemDeactivatedAfterEdit()) session.sealEdit();

    glm::vec2 scale = summary.uv.scale;
    if (ImGui::DragFloat2(Label("Scale", summary.mixedScale).c_str(), &scale.x, 0.01f, 0.0f, 0.0f, "%.3f"))
        FaceTexturing::SetScale(session, targets, scale, "tex.scale");
    if (ImGui::IsItemDeactivatedAfterEdit()) session.sealEdit();

    float rotation = summary.rotation;
    if (ImGui::DragFloat(Label("Rotation", summary.mixedRotation).c_str(), &rotation, 0.5f, -180.0f, 180.0f, "%.1f deg"))
        FaceTexturing::SetRotation(session, targets, rotation, "tex.rotation");
    if (ImGui::IsItemDeactivatedAfterEdit()) session.sealEdit();

    if (ImGui::Button("Rot -90")) FaceTexturing::Rotate(session, targets, -90.0f);
    ImGui::SameLine();
    if (ImGui::Button("Rot +90")) FaceTexturing::Rotate(session, targets, 90.0f);
    ImGui::SameLine();
    if (ImGui::Button("Flip U")) FaceTexturing::Flip(session, targets, true);
    ImGui::SameLine();
    if (ImGui::Button("Flip V")) FaceTexturing::Flip(session, targets, false);
    ImGui::SameLine();
    if (ImGui::Button("Reset")) FaceTexturing::ResetUV(session, targets);

    const float step = m_nudgeStep > 0.0f ? m_nudgeStep : static_cast<float>(session.gridSize());
    ImGui::SetNextItemWidth(70.0f);
    ImGui::DragFloat("##step", &m_nudgeStep, 0.1f, 0.0f, 1024.0f,
                     m_nudgeStep > 0.0f ? "%.1f" : "grid");
    ImGui::SameLine();
    if (ImGui::ArrowButton("##left", ImGuiDir_Left))  FaceTexturing::Nudge(session, targets, { step, 0.0f });
    ImGui::SameLine();
    if (ImGui::ArrowButton("##right", ImGuiDir_Right)) FaceTexturing::Nudge(session, targets, { -step, 0.0f });
    ImGui::SameLine();
    if (ImGui::ArrowButton("##up", ImGuiDir_Up))      FaceTexturing::Nudge(session, targets, { 0.0f, step });
    ImGui::SameLine();
    if (ImGui::ArrowButton("##down", ImGuiDir_Down))  FaceTexturing::Nudge(session, targets, { 0.0f, -step });
    ImGui::SameLine();
    ImGui::TextDisabled("Step");

    ImGui::SetNextItemWidth(110.0f);
    ImGui::DragFloat2("##repeat", &m_repeat.x, 0.1f, 0.1f, 64.0f, "%.1f");
    ImGui::SameLine();
    if (ImGui::Button("Fit to face"))
    {
        FaceTexturing::FitToFace(session, targets, [](const std::string& name)
        {
            const TextureLibrary::Info& info = TextureLibrary::Get().info(name);
            return glm::ivec2(info.width, info.height);
        }, m_repeat);
    }

    ImGui::Separator();

    FaceTexturing::FaceClipboard& clipboard = session.textureClipboard();
    FaceTexturing::PasteOptions& options = session.pasteOptions();

    if (ImGui::Button("Copy from first face"))
        FaceTexturing::Copy(session, targets.front(), clipboard);
    ImGui::SameLine();
    ImGui::BeginDisabled(!clipboard.valid);
    if (ImGui::Button("Paste")) FaceTexturing::PasteFromClipboard(session, targets);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::Checkbox("Material", &options.material);
    ImGui::SameLine();
    ImGui::Checkbox("UV", &options.uv);

    ImGui::BeginDisabled(!options.uv);
    ImGui::Checkbox("Wrap around edges", &options.wrap);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("On: the pattern continues across the shared edge (like Hammer's align-to-face).\n"
                          "Off: the same world-space projection is applied as is; fine for parallel faces,\n"
                          "but stretches the texture on faces turned away from the source.");

    ImGui::Checkbox("Chain", &options.chain);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("After pasting, the painted face becomes the source.\n"
                          "Click faces one after another and the pattern flows around the corners.\n"
                          "Off: every face is aligned to the same source face.");

    if (clipboard.valid) ImGui::TextDisabled("Clipboard: %s", clipboard.materialName.c_str());
    ImGui::TextDisabled("Alt+RMB on a face: apply texture from the selected face (Alt+click selects a face)");
}
