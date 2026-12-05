//
//  InspectorComponents.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 13.10.26.
//

#include "ComponentInspector.h"

#include "InspectorPanel.h"
#include "AssetsPanel.h"
#include "EditorManager.h"
#include "LevelEditController.h"

#include "core/ProjectManager.h"
#include "scene/SceneManager.h"
#include "scene/Entity.h"

#include "components/TransformComponent.h"
#include "components/RigidbodyComponent.h"
#include "components/ColliderComponent.h"
#include "components/MovementComponent.h"
#include "components/AnimatorComponent.h"
#include "components/CameraComponent.h"
#include "components/ScriptComponent.h"
#include "components/AudioComponent.h"
#include "components/LightComponent.h"
#include "components/MeshComponent.h"
#include "level/Level.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <cerrno>
#include <cstring>
#include <iostream>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern "C" char** environ;
#endif

#include "../vendor/IconsMaterialDesignIcons.h"
#include "../vendor/tinyfiledialogs.h"

static bool ToggleSwitch(const char* str_id, bool* v)
{
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    // Полная высота строки для правильного выравнивания в интерфейсе
    float full_height = ImGui::GetFrameHeight();
    // Визуальная высота самого свитча (как у вас — 60% от строки)
    float height = full_height * 0.65f; 
    float width = height * 1.65f;
    float radius = height * 0.50f;

    // Центрируем свитч по вертикали внутри строки
    float offset_y = (full_height - height) * 0.5f;

    // Невидимая кнопка занимает полную высоту строки — так проще кликать и не ломается SameLine()
    ImGui::InvisibleButton(str_id, ImVec2(width, full_height));
    bool clicked = ImGui::IsItemClicked();
    if (clicked)
        *v = !*v;

    // Независимая от внутренних структур ImGui плавная анимация
    ImGuiID id = ImGui::GetItemID();
    ImGuiStorage* storage = ImGui::GetStateStorage();
    float t = storage->GetFloat(id, *v ? 1.0f : 0.0f);

    float anim_speed = 10.0f; // Скорость анимации
    float target = *v ? 1.0f : 0.0f;
    if (t != target)
    {
        float step = ImGui::GetIO().DeltaTime * anim_speed;
        t = (t < target) ? ImMin(t + step, target) : ImMax(t - step, target);
        storage->SetFloat(id, t);
    }

    // Цвета (с легким осветлением при наведении)
    ImVec4 col_off = ImGui::IsItemHovered() ? ImVec4(0.45f, 0.45f, 0.45f, 1.0f) : ImVec4(0.35f, 0.35f, 0.35f, 1.0f);
    ImVec4 col_on  = ImGui::IsItemHovered() ? ImVec4(0.25f, 0.48f, 0.25f, 1.0f) : ImVec4(0.25f, 0.45f, 0.25f, 1.0f);
    ImU32 col_bg   = ImGui::GetColorU32(ImLerp(col_off, col_on, t));

    // Отрисовка со смещением offset_y
    ImVec2 rect_min(p.x, p.y + offset_y);
    ImVec2 rect_max(p.x + width, p.y + offset_y + height);
    draw_list->AddRectFilled(rect_min, rect_max, col_bg, radius);

    float circle_x = p.x + radius + t * (width - radius * 2.0f);
    float circle_y = p.y + offset_y + radius;
    // Небольшой отступ внутри капсулы (1.5px), чтобы кружок не прилипал к краям
    draw_list->AddCircleFilled(ImVec2(circle_x, circle_y), radius - 1.5f, IM_COL32(245, 245, 245, 255));

    return clicked;
}

void ComponentInspector::Render(Component* component, InspectorPanel* panel)
{
    if (!component || component->isPendingKill) return;
    
    std::type_index id = component->GetTypeIndex();
    auto it = registry.find(id);
    
    ImGui::PushID(component);
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImVec4 cardBackground(44.0f / 255.0f, 44.0f / 255.0f,
                                52.0f / 255.0f, 1.0f);
    const ImVec4 headerBackground(
        cardBackground.x + 8.0f / 255.0f,
        cardBackground.y + 8.0f / 255.0f,
        cardBackground.z + 8.0f / 255.0f,
        cardBackground.w);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, cardBackground);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, style.FrameRounding);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, style.FrameBorderSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, style.FramePadding);
    ImGui::BeginChild("##ComponentCard", ImVec2(0, 0),
        ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    
    const bool isTransform = component->owner &&
                             component == component->owner->getTransformPtr();
    const char* icon = ICON_MDI_COG_OUTLINE;
    if (id == typeid(TransformComponent)) icon = ICON_MDI_AXIS_ARROW;
    else if (id == typeid(MeshComponent)) icon = ICON_MDI_SHAPE;
    else if (id == typeid(AnimatorComponent)) icon = ICON_MDI_ANIMATION;
    else if (id == typeid(AudioComponent)) icon = ICON_MDI_VOLUME_HIGH;
    else if (id == typeid(ScriptComponent)) icon = ICON_MDI_SCRIPT_TEXT_OUTLINE;
    else if (id == typeid(MovementComponent)) icon = ICON_MDI_RUN;
    else if (id == typeid(ColliderComponent)) icon = ICON_MDI_CUBE_OUTLINE;
    else if (id == typeid(RigidbodyComponent)) icon = ICON_MDI_WEIGHT;
    else if (id == typeid(LightComponent)) icon = ICON_MDI_LIGHTBULB;
    else if (id == typeid(CameraComponent)) icon = ICON_MDI_CAMERA_OUTLINE;

    const char* displayName = it != registry.end()
        ? it->second.displayName.c_str()
        : typeid(*component).name();
    ImGui::PushStyleColor(ImGuiCol_Header, headerBackground);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, headerBackground);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, headerBackground);
    const bool isOpen = ImGui::TreeNodeEx(
        "##ComponentHeader",
        ImGuiTreeNodeFlags_DefaultOpen |
        ImGuiTreeNodeFlags_Framed |
        ImGuiTreeNodeFlags_AllowOverlap |
        ImGuiTreeNodeFlags_NoTreePushOnOpen);
    ImGui::PopStyleColor(3);

    ImGui::SameLine();
    ImGui::TextUnformatted(icon);
    ImGui::SameLine();
    if (component->enabled) {
        ImGui::TextUnformatted(displayName);
    } else {
        ImGui::TextDisabled("%s", displayName);
    }

    const float buttonWidth = ImGui::GetFrameHeight();
    const float menuX = ImGui::GetWindowContentRegionMax().x - buttonWidth;
    const bool hasContextMenu = !isTransform && component->owner;
    if (!isTransform)
    {
        const float toggleWidth = ImGui::GetFrameHeight() * 0.65f * 1.65f;
        const float rightX = hasContextMenu
            ? menuX - style.ItemSpacing.x
            : ImGui::GetWindowContentRegionMax().x;
        const float toggleX = rightX - toggleWidth;
        ImGui::SameLine();
        if (ImGui::GetCursorPosX() < toggleX)
            ImGui::SetCursorPosX(toggleX);
        ToggleSwitch("##ComponentEnabled", &component->enabled);
    }

    if (hasContextMenu) {
        ImGui::SameLine();
        if (ImGui::GetCursorPosX() < menuX)
            ImGui::SetCursorPosX(menuX);

        if (ImGui::Button(ICON_MDI_DOTS_VERTICAL, ImVec2(buttonWidth, buttonWidth)))
            ImGui::OpenPopup("ComponentContextMenu");

        if (ImGui::BeginPopup("ComponentContextMenu"))
        {
            ImGui::SeparatorText("Component");

            if (ImGui::MenuItem(ICON_MDI_DELETE " Remove")) {
              component->owner->destroyComponent(component);
            }

            ImGui::EndPopup();
        }
    }

    if (isOpen) {
        ImGui::TreePush("##ComponentContents");
        const float rightPadding = 10.0f;
        const float bottomPadding = 6.0f;
        const float bodyWidth = ImGui::GetContentRegionAvail().x - rightPadding;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        const bool bodyVisible = ImGui::BeginChild(
            "##ComponentBody", ImVec2(bodyWidth, 0.0f), ImGuiChildFlags_AutoResizeY,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        if (bodyVisible && !component->isPendingKill && it != registry.end())
        {
            ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(35, 35, 43, 255));
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(38, 38, 46, 255));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(29+12, 29+12, 37+12, 255));
            ImGui::BeginDisabled(!component->enabled);
            it->second.renderFunc(component, panel);
            ImGui::EndDisabled();
            ImGui::PopStyleColor(3);
            ImGui::Dummy(ImVec2(0.0f, bottomPadding));
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::TreePop();
    }

    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
    ImGui::Spacing();
    ImGui::PopID();
}

std::string ComponentInspector::GetName(std::type_index id) {
    auto it = registry.find(id);
    return (it != registry.end()) ? it->second.displayName : id.name();
}

static bool BeginPropertyTable(const char* id)
{
    if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchProp))
        return false;

    ImGui::TableSetupColumn("Property", ImGuiTableColumnFlags_WidthStretch, 0.32f);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.68f);
    return true;
}

static void DrawPropertyLabel(const char* label)
{
    const ImVec4 textColor = ImGui::GetStyle().Colors[ImGuiCol_Text];
    ImGui::TextColored(ImVec4(textColor.x * 0.88f, textColor.y * 0.88f,
                              textColor.z * 0.88f, textColor.w),
                       "%s", label);
}

static void PushComponentDropdownStyle()
{
    const ImGuiStyle& style = ImGui::GetStyle();
    ImGui::PushStyleColor(ImGuiCol_PopupBg, style.Colors[ImGuiCol_FrameBg]);
    ImGui::PushStyleVar(
        ImGuiStyleVar_WindowPadding,
        ImVec2(style.WindowPadding.x, style.WindowPadding.y + 6.0f));
}

static void PopComponentDropdownStyle()
{
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

static bool DrawComponentCombo(const char* label, int* currentItem,
                               const char* const items[], int itemCount)
{
    PushComponentDropdownStyle();
    const bool changed = ImGui::Combo(label, currentItem, items, itemCount);
    PopComponentDropdownStyle();
    return changed;
}

static void BeginPropertyRow(const char* label)
{
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    DrawPropertyLabel(label);
    ImGui::TableSetColumnIndex(1);
    ImGui::SetNextItemWidth(-1.0f);
}

static bool DrawVec3Control(const std::string& label, glm::vec3& values, float resetValue,
                            bool* linkedAxes = nullptr)
{
    ImGuiIO& io = ImGui::GetIO();
    auto boldFont = io.Fonts->Fonts[1];
    
    ImGui::PushID(label.c_str());

    bool linkedAxesChanged = false;
    if (linkedAxes)
    {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::AlignTextToFramePadding();
        DrawPropertyLabel(label.c_str());
        ImGui::SameLine();
        const bool wasLinked = *linkedAxes;
        if (wasLinked) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_HeaderActive]);
        }
        const char* linkIcon = *linkedAxes ? ICON_MDI_LINK_VARIANT : ICON_MDI_LINK_VARIANT_OFF;
        if (ImGui::SmallButton(linkIcon)) {
            *linkedAxes = !*linkedAxes;
            linkedAxesChanged = true;
            if (*linkedAxes) values = glm::vec3(values.x);
        }
        if (wasLinked) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(*linkedAxes ? "Scale axes linked" : "Scale axes independent");
        }
        ImGui::TableSetColumnIndex(1);
        ImGui::SetNextItemWidth(-1.0f);
    }
    else
    {
        BeginPropertyRow(label.c_str());
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 0, 0 });
    
    float lineHeight = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2.0f;
    ImVec2 buttonSize = { lineHeight + 3.0f, lineHeight };
    const float inputWidth = (ImGui::GetContentRegionAvail().x - buttonSize.x * 3.0f) / 3.0f;
    
    bool isChangedX = false;
    bool isChangedY = false;
    bool isChangedZ = false;
    
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.8f, 0.0f, 0.25f, 0.3f });
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.8f, 0.0f, 0.25f, 0.4f });
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.8f, 0.0f, 0.25f, 0.7f });
    
    ImGui::PushFont(boldFont);
    if (ImGui::Button("X", buttonSize)) {
        if (linkedAxes && *linkedAxes) values = glm::vec3(resetValue);
        else values.x = resetValue;
        isChangedX = true;
    }
    ImGui::PopFont();
    
    ImGui::PopStyleColor(3);
    
    ImGui::SameLine();
    ImGui::SetNextItemWidth(inputWidth);
    if (ImGui::DragFloat("##X", &values.x, 0.1f, 0.0f, 0.0f, "%.2f")) {
        if (linkedAxes && *linkedAxes) values = glm::vec3(values.x);
        isChangedX = true;
    }
    ImGui::SameLine();
    
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.25f, 0.8f, 0.25f, 0.3f });
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.25f, 0.8f, 0.25f, 0.4f });
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.25f, 0.8f, 0.25f, 0.7f });
    
    ImGui::PushFont(boldFont);
    if (ImGui::Button("Y", buttonSize)) {
        if (linkedAxes && *linkedAxes) values = glm::vec3(resetValue);
        else values.y = resetValue;
        isChangedY = true;
    }
    ImGui::PopFont();
    
    ImGui::PopStyleColor(3);
    
    ImGui::SameLine();
    ImGui::SetNextItemWidth(inputWidth);
    if (ImGui::DragFloat("##Y", &values.y, 0.1f, 0.0f, 0.0f, "%.2f")) {
        if (linkedAxes && *linkedAxes) values = glm::vec3(values.y);
        isChangedY = true;
    }
    ImGui::SameLine();
    
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.1f, 0.25f, 0.8f, 0.3f });
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{ 0.1f, 0.25f, 0.8f, 0.4f });
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{ 0.1f, 0.25f, 0.8f, 0.7f });
    
    ImGui::PushFont(boldFont);
    if (ImGui::Button("Z", buttonSize)) {
        if (linkedAxes && *linkedAxes) values = glm::vec3(resetValue);
        else values.z = resetValue;
        isChangedZ = true;
    }
    ImGui::PopFont();
    
    ImGui::PopStyleColor(3);
    
    ImGui::SameLine();
    ImGui::SetNextItemWidth(inputWidth);
    if (ImGui::DragFloat("##Z", &values.z, 0.1f, 0.0f, 0.0f, "%.2f")) {
        if (linkedAxes && *linkedAxes) values = glm::vec3(values.z);
        isChangedZ = true;
    }
    
    ImGui::PopStyleVar();
    ImGui::PopID();
    
    return linkedAxesChanged || isChangedX || isChangedY || isChangedZ;
}

static void DrawTransformComponent(TransformComponent* transform)
{
    if (!BeginPropertyTable("TransformProperties")) return;
    static bool scaleAxesLinked = true;

    glm::vec3 pos = transform->getPosition();
    if (DrawVec3Control("Position", pos, 0.0f)) {
        transform->setPosition(pos);
    }
    
    glm::vec3 eulerAngles = transform->getRotation();
    
    if (DrawVec3Control("Rotation", eulerAngles, 0.0f)) {
        transform->setRotation(eulerAngles);
    }
    
    glm::vec3 scale = transform->getScale();
    if (DrawVec3Control("Scale", scale, 1.0f, &scaleAxesLinked)) {
        transform->setScale(scale);
    }
    ImGui::EndTable();
}

static void DrawBits(const char* label, uint32_t& bitmask)
{
    BeginPropertyRow(label);
    ImGui::PushID(label);
    
    // Сетка 4х4 для 16 слоев (если нужно 32, сделайте 8х4 или 4х8)
    const int numRows = 2;
    const int numCols = 8;
    
    // Делаем кнопки маленькими и квадратными
    float buttonWidth = (ImGui::GetContentRegionAvail().x - 4.0f * (numCols - 1)) / numCols;
    if (buttonWidth > 25.0f) buttonWidth = 25.0f;
    if (buttonWidth < 12.0f) buttonWidth = 12.0f;
    ImVec2 buttonSize = ImVec2(buttonWidth, buttonWidth);
    
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 4));
    
    for (int row = 0; row < numRows; ++row)
    {
        for (int col = 0; col < numCols; ++col)
        {
            int bitIndex = row * numCols + col;
            uint32_t bitValue = (1 << bitIndex);
            bool isSet = (bitmask & bitValue) != 0;
            
            // Если бит активен — подсвечиваем кнопку
            if (isSet)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.4f, 0.2f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.12f, 0.33f, 0.18f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.05f, 0.18f, 0.10f, 1.0f));
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.15f, 0.15f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.05f, 0.05f, 0.05f, 1.0f));
            }
            
            // Название кнопки — просто индекс бита (от 1 до 16 для удобства человека)
            char buf[4];
            snprintf(buf, sizeof(buf), "%d", bitIndex);
            
            ImGui::PushID(bitIndex);
            if (ImGui::Button(buf, buttonSize))
            {
                if (isSet) {
                    bitmask &= ~bitValue; // Выключаем бит
                } else {
                    bitmask |= bitValue;  // Включаем бит
                }
            }
            
            // Всплывающая подсказка при наведении на бит
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Bit %d (Value: %u)", bitIndex, bitValue);
            }
            ImGui::PopID();
            
            ImGui::PopStyleColor(3);
            
            // Если это не последняя колонка — рисуем на той же строке
            if (col < numCols - 1) {
                ImGui::SameLine();
            }
        }
    }
    
    ImGui::PopStyleVar();
    ImGui::PopID();
}

static void DrawMeshComponent(MeshComponent* comp)
{
    if (!BeginPropertyTable("MeshProperties")) return;
    BeginPropertyRow("Source");
    
    char pathBuffer[256];
    std::snprintf(pathBuffer, sizeof(pathBuffer), "%s", comp->path.c_str());
    ImGui::InputText("##Path", pathBuffer, sizeof(pathBuffer), ImGuiInputTextFlags_ReadOnly);
    
    ImGui::PushStyleColor(ImGuiCol_DragDropTarget, IM_COL32(0, 0, 0, 0));
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_ITEM", ImGuiDragDropFlags_AcceptBeforeDelivery))
        {
            AssetDragPayload* info = static_cast<AssetDragPayload*>(payload->Data);
            
            const bool isModel = info->type == AssetType_Mesh;
            
            const ImVec2 fieldMin = ImGui::GetItemRectMin();
            const ImVec2 fieldMax = ImGui::GetItemRectMax();
            const ImU32 color = isModel ? IM_COL32(80, 190, 110, 230) : IM_COL32(220, 100, 70, 230);
            ImGui::GetWindowDrawList()->AddRect(fieldMin, fieldMax, color, 0.0f, 0, 1.0f);

            if (payload->IsDelivery() && isModel)
            {
                comp->loadModel(info->path);
            }
        }
        ImGui::EndDragDropTarget();
    }
    ImGui::PopStyleColor();
    
    if (comp->mesh)
    {
        DrawBits("Render Layer", comp->layer);
    }
    ImGui::EndTable();
}

void DrawLevelInspector(Level* comp)
{
    bool isEditing = g_EditorManager && g_EditorManager->levelEditController().isEditing(comp);
    const bool isBaking = comp->isBaking();

    if (isEditing)
    {
        if (ImGui::Button("Done") && g_EditorManager)
        {
            auto& controller = g_EditorManager->levelEditController();
            if (controller.save(comp))
            {
                controller.end(comp);
                isEditing = false;
            }
        }
        if (isEditing && g_EditorManager->levelEditController().isDirty(comp))
            ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "Unsaved changes");
        if (isEditing && !comp->bakeStatus.empty() && comp->bakeStatus != "Editing geometry")
            ImGui::TextWrapped("%s", comp->bakeStatus.c_str());
        ImGui::Separator();
    }
    else
    {
        if (ImGui::Button("Edit") && g_EditorManager)
        {
            g_EditorManager->levelEditController().begin(comp);
            isEditing = g_EditorManager->levelEditController().isEditing(comp);
        }
        ImGui::Separator();

        if (!isEditing && ImGui::CollapsingHeader("TrenchBroom Import", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Source");
            ImGui::SameLine();

            char pathBuffer[256];
            std::snprintf(pathBuffer, sizeof(pathBuffer), "%s", comp->document.sourceMap.c_str());
            ImGui::InputText("##Path", pathBuffer, sizeof(pathBuffer), ImGuiInputTextFlags_ReadOnly);

            ImGui::PushStyleColor(ImGuiCol_DragDropTarget, IM_COL32(0, 0, 0, 0));
            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_ITEM", ImGuiDragDropFlags_AcceptBeforeDelivery))
                {
                    AssetDragPayload* info = static_cast<AssetDragPayload*>(payload->Data);
                    const bool isMap = info->type == AssetType_Map;
                    const ImVec2 fieldMin = ImGui::GetItemRectMin();
                    const ImVec2 fieldMax = ImGui::GetItemRectMax();
                    const ImU32 color = isMap ? IM_COL32(80, 190, 110, 230) : IM_COL32(220, 100, 70, 230);
                    ImGui::GetWindowDrawList()->AddRect(fieldMin, fieldMax, color, 0.0f, 0, 1.0f);

                    if (payload->IsDelivery() && isMap && g_EditorManager && !isBaking)
                        g_EditorManager->levelEditController().importAsset(comp, info->path);
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::PopStyleColor();

            ImGui::BeginDisabled(comp->document.sourceMap.empty() || isBaking);
            if (ImGui::Button("Reimport") && g_EditorManager)
                g_EditorManager->levelEditController().reimportSource(comp);
            ImGui::EndDisabled();
        }
    }

    if (isEditing) return;

    if (g_EditorManager && g_EditorManager->levelEditController().isDirty(comp))
    {
        if (ImGui::Button("Save scene")) g_EditorManager->levelEditController().save(comp);
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "Unsaved changes");
    }

    if (ImGui::CollapsingHeader("Lightmap Baking", ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (isBaking)
        {
            ImGui::ProgressBar(comp->bakeProgress());
            if (ImGui::Button("Cancel bake")) comp->cancelBake();
        }
        else if (ImGui::Button("Bake lighting"))
        {
            comp->bakeLighting();
        }

        if (comp->isLightmapOutdated())
            ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "Lightmap is outdated");

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Lightmap density");
        ImGui::SameLine();
        if (ImGui::DragFloat("##lightmap_density", &comp->lightmapTexelsPerUnit, 0.01f, 0.01f, 16.0f, "%.4f"))
            comp->markDirty();
        ImGui::TextDisabled("Rebuild UVs after changing this value.");

        ImGui::BeginDisabled(isBaking || comp->document.solids.empty());
        if (ImGui::Button("Rebuild Lightmap UVs"))
            comp->rebuildLightmapUVs();
        ImGui::EndDisabled();

        WorldScene* scene = SceneManager::Get().getActiveScene();
        ImGui::SameLine();
        ImGui::BeginDisabled(isBaking || !scene || scene->m_filePath.empty());
        if (ImGui::Button("Delete lightmap"))
            ImGui::OpenPopup("DeleteLightmapConfirm");
        ImGui::EndDisabled();

        if (ImGui::BeginPopupModal("DeleteLightmapConfirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("Delete the baked lightmap cache?");
            ImGui::TextDisabled("You can bake it again later.");
            if (ImGui::Button("Delete"))
            {
                comp->removeLightmap();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (!comp->bakeStatus.empty())
            ImGui::TextUnformatted(comp->bakeStatus.c_str());
    }
}

static void DrawCollisionComponent(ColliderComponent* comp)
{
    if (!BeginPropertyTable("CollisionProperties")) return;
    DrawVec3Control("Shape Offset", comp->centerOffset, 0.0f);
    DrawVec3Control("Half Extents", comp->boxHalfExtents, -16.0f);
    
    const char* items[] = {
        "Static",
        "Character Movement",
        "Character Hitbox",
        "Interactive",
        "Projectile",
        "Debris"
    };
    
    int layer = comp->layer;
    
    BeginPropertyRow("Layer");
    if (DrawComponentCombo("##Layer", &layer, items, IM_ARRAYSIZE(items)))
    {
        comp->layer = layer;
    }

    BeginPropertyRow("Trigger");
    ImGui::Checkbox("##Trigger", &comp->isTrigger);

    ImGui::EndTable();
}

static void DrawRigidbodyComponent(RigidbodyComponent* comp)
{
    if (!BeginPropertyTable("RigidbodyProperties")) return;
    static constexpr const char* typeNames[] = {
        "Dynamic",
        "Kinematic",
    };
    int type = static_cast<int>(comp->bodyType);
    
    BeginPropertyRow("Type");
    if (DrawComponentCombo("##bodyType", &type, typeNames, IM_ARRAYSIZE(typeNames)))
    {
        comp->bodyType = static_cast<PhysicsBodyType>(type);
    }
    
    BeginPropertyRow("Restitution");
    ImGui::DragFloat("##restitution", &comp->restitution, 0.1f, 0.0f, 1.0f, "%.1f");
    
    BeginPropertyRow("Friction");
    ImGui::DragFloat("##friction", &comp->friction, 0.1f, 0.0f, 1.0f, "%.1f");
    
    BeginPropertyRow("Mass");
    ImGui::DragFloat("##mass", &comp->mass, 0.5f, 0.0f, 1000.0f, "%.1f");
    
    BeginPropertyRow("Gravity factor");
    ImGui::DragFloat("##gravityFactor", &comp->gravityFactor, 0.1f, 0.0f, 10.0f, "%.1f");
    ImGui::EndTable();
}

static void DrawAudioDetails(AudioComponent* component)
{
    // 1. Управление воспроизведением (Кнопки Play / Pause / Stop в один ряд)
    if (component->IsPlaying()) {
        // Если играет, показываем кнопку Pause (в miniaudio это просто Stop)
        if (ImGui::Button("Pause##SoundPause")) {
            component->stop();
        }
    } else {
        if (ImGui::Button("Play##SoundPlay")) {
            component->play();
        }
    }
    
    ImGui::SameLine();
    if (ImGui::Button("Stop##SoundStop")) {
        component->stop();
        component->SetPlaybackTime(0.0f); // Сбрасываем в начало
    }
    
    ImGui::SameLine();
    bool isLooping = component->IsLooping();
    if (ImGui::Checkbox("Looping##SoundLooping", &isLooping)) {
        component->setLooping(isLooping);
    }
    
    //    // 2. Прогресс-бар воспроизведения
    float currentTime = component->GetPlaybackTime();
    float totalTime = component->m_length;
    float progress = (totalTime > 0.0f) ? (currentTime / totalTime) : 0.0f;
    
    // Форматируем текст времени: "01:23 / 03:45"
    char timeBuffer[64];
    snprintf(timeBuffer, sizeof(timeBuffer), "%.1fs / %.1fs", currentTime, totalTime);
    
    // Отрисовка прогресс-бара
    ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), timeBuffer);
    
    //    // Интерактивная перемотка (Slider), если хочется кликать по таймлайну
    //    float seekTime = currentTime;
    //    if (ImGui::SliderFloat("Seek", &seekTime, 0.0f, totalTime, " ")) {
    //        component->SetCurrentTime(seekTime);
    //    }
    //
    //    // 3. Основные настройки звука
    //    // Настройки громкости
    //    float volume = component->GetVolume();
    //    if (ImGui::SliderFloat("Volume", &volume, 0.0f, 2.0f, "%.2f")) {
    //        component->setVolume(volume);
    //    }
}

static void DrawAudioComponent(AudioComponent* comp)
{
    if (!BeginPropertyTable("AudioProperties")) return;
    BeginPropertyRow("Source");
    char buffer[256];
    snprintf(buffer, sizeof(buffer), "%s", comp->path.c_str());
    
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x -
                            ImGui::GetFrameHeightWithSpacing());
    ImGui::InputText("##Path", buffer, 256, ImGuiInputTextFlags_ReadOnly);
    ImGui::SameLine();
    if (ImGui::Button("..."))
    {
        char const * filter[2] = { "*.mp3", "*.wav" };
        const auto soundsPath = ProjectManager::Get().assetsPath() / "sounds";
        const char* path = tinyfd_openFileDialog(NULL, soundsPath.string().c_str(), 2, filter, NULL, 0);
        
        if (path != nullptr)
        {
            comp->init(path);
            
            const auto base_path = ProjectManager::Get().assetsPath();
            auto rel_path = std::filesystem::relative(path, base_path);
            comp->path = rel_path.string();
        }
    }
    ImGui::EndTable();
    
    if (comp->m_isInitialized)
    {
        DrawAudioDetails(comp);
    }
}

static void DrawLightComponent(LightComponent *comp)
{
    if (!BeginPropertyTable("LightProperties")) return;
    static constexpr const char* lightTypeNames[] = {
        "Directional",
        "Point",
        "Spot"
    };

    int type = static_cast<int>(comp->type);
    BeginPropertyRow("Type");
    if (DrawComponentCombo("##type", &type, lightTypeNames, IM_ARRAYSIZE(lightTypeNames)))
    {
        comp->type = static_cast<LightType>(type);
    }

    static constexpr const char* lightModeNames[] = {
        "Realtime",
        "Baked",
        "Baked + Realtime"
    };
    int mode = static_cast<int>(comp->mode);
    BeginPropertyRow("Mode");
    if (DrawComponentCombo("##mode", &mode, lightModeNames, IM_ARRAYSIZE(lightModeNames)))
    {
        comp->mode = static_cast<LightMode>(mode);
    }

    BeginPropertyRow("Color");
    ImGui::ColorEdit3("##color", &comp->color.x);
    BeginPropertyRow("Intensity");
    ImGui::DragFloat("##intensity", &comp->intensity, 0.1f, 0.0f, 100000.0f, "%.2f");
    BeginPropertyRow("Cast Shadows");
    ImGui::Checkbox("##castShadows", &comp->castShadows);

    if (comp->type != LightType::Directional)
    {
        BeginPropertyRow("Range");
        ImGui::DragFloat("##range", &comp->range, 1.0f, 0.01f, 100000.0f, "%.2f");
        BeginPropertyRow("Linear");
        ImGui::DragFloat("##linear", &comp->linear, 0.001f, 0.0f, 1000.0f, "%.4f");
        BeginPropertyRow("Quadratic");
        ImGui::DragFloat("##quadratic", &comp->quadratic, 0.001f, 0.0f, 1000.0f, "%.4f");
    }
    if (comp->type == LightType::Spot)
    {
        BeginPropertyRow("Spot Angle");
        ImGui::SliderFloat("##spotAngle", &comp->spotAngle, 1.0f, 89.0f, "%.1f deg");
    }
    ImGui::EndTable();
}

static void DrawScriptProperties(ScriptComponent* component)
{
    if (!component) return;

    const auto& properties = component->getScriptProperties();
    if (!BeginPropertyTable("ScriptProperties")) return;

    bool hasVisibleProperties = false;
    for (const ScriptPropertyDescriptor& property : properties)
    {
        if (property.hidden || property.kind == ScriptPropertyKind::Unsupported) continue;

        nlohmann::json value = component->getPropertyValue(property.name);
        if (value.is_null() && property.kind != ScriptPropertyKind::Reference) continue;

        hasVisibleProperties = true;
        if (!property.header.empty())
        {
            // ImGui::TableNextRow();
            // ImGui::TableSetColumnIndex(0);
            // ImGui::TextColored(ImVec4(0.3f, 0.7f, 1.0f, 1.0f), "%s",
            //                    property.header.c_str());
            ImGui::SeparatorText(property.header.c_str());
            // ImGui::TableSetColumnIndex(1);
            // ImGui::Separator();
        }

        ImGui::PushID(property.name.c_str());
        BeginPropertyRow(property.name.c_str());
        Entity* referenceTarget = nullptr;
        bool showReferenceTooltip = false;
        const bool hasReference = property.kind == ScriptPropertyKind::Reference &&
                                  value.is_object();

        switch (property.kind)
        {
            case ScriptPropertyKind::Float:
            {
                float current = value.get<float>();
                const bool changed = property.hasRange
                    ? ImGui::SliderFloat("##value", &current, property.rangeMin, property.rangeMax)
                    : ImGui::DragFloat("##value", &current, 0.05f);
                if (changed) component->setPropertyValue(property.name, current);
                break;
            }
            case ScriptPropertyKind::Integer:
            {
                int current = value.get<int>();
                const bool changed = property.hasRange
                    ? ImGui::SliderInt("##value", &current,
                                       static_cast<int>(property.rangeMin),
                                       static_cast<int>(property.rangeMax))
                    : ImGui::DragInt("##value", &current);
                if (changed) component->setPropertyValue(property.name, current);
                break;
            }
            case ScriptPropertyKind::Boolean:
            {
                bool current = value.get<bool>();
                if (ImGui::Checkbox("##value", &current))
                    component->setPropertyValue(property.name, current);
                break;
            }
            case ScriptPropertyKind::String:
            {
                std::string current = value.get<std::string>();
                char buffer[512] = {};
                std::strncpy(buffer, current.c_str(), sizeof(buffer) - 1);
                if (ImGui::InputText("##value", buffer, sizeof(buffer)))
                    component->setPropertyValue(property.name, std::string(buffer));
                break;
            }
            case ScriptPropertyKind::Reference:
            {
                referenceTarget = hasReference
                    ? component->getPropertyReference(property.name)
                    : nullptr;
                std::string buttonLabel = hasReference
                    ? value.value("display", "Linked " + property.typeName)
                    : "None (" + property.typeName + ")";
                if (hasReference && property.typeName != "Entity")
                    buttonLabel += " [" + property.typeName + "]";
                ImGui::PushStyleColor(ImGuiCol_Button,
                                      hasReference ? ImVec4(0.2f, 0.4f, 0.2f, 1.0f)
                                                   : ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
                ImGui::Button((buttonLabel + "##value").c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 0));
                showReferenceTooltip = ImGui::IsItemHovered();
                ImGui::PopStyleColor();

                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload* payload =
                            ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY"))
                    {
                        Entity* target = *static_cast<Entity**>(payload->Data);
                        component->setPropertyReference(property.name, target);
                    }
                    ImGui::EndDragDropTarget();
                }
                if (ImGui::BeginPopupContextItem("script_reference_context"))
                {
                    if (ImGui::MenuItem("Clear Reference"))
                        component->clearPropertyReference(property.name);
                    ImGui::EndPopup();
                }
                break;
            }
            case ScriptPropertyKind::Unsupported:
                break;
        }

        if (property.kind == ScriptPropertyKind::Reference && showReferenceTooltip)
        {
            ImGui::BeginTooltip();
            ImGui::TextDisabled("Link to %s", property.typeName.c_str());
            if (referenceTarget)
            {
                std::vector<std::string> pathParts;
                for (Entity* current = referenceTarget; current; current = current->getParent())
                    pathParts.push_back(current->getName());

                std::string hierarchyPath;
                for (auto it = pathParts.rbegin(); it != pathParts.rend(); ++it)
                {
                    if (!hierarchyPath.empty()) hierarchyPath += "/";
                    hierarchyPath += *it;
                }
                ImGui::TextUnformatted(hierarchyPath.c_str());
            }
            else
            {
                ImGui::TextDisabled(hasReference ? "Target unavailable" : "No entity assigned");
            }
            if (!property.tooltip.empty())
            {
                ImGui::Separator();
                ImGui::TextWrapped("%s", property.tooltip.c_str());
            }
            ImGui::EndTooltip();
        }
        else if (!property.tooltip.empty() && ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", property.tooltip.c_str());
        }
        ImGui::PopID();
    }

    ImGui::EndTable();

    if (!hasVisibleProperties)
    {
        ImGui::TextDisabled("No exposed script properties.");
    }
}

static void OpenScriptFile(const std::filesystem::path& path)
{
    if (path.empty()) return;

#if defined(_WIN32)
    const HINSTANCE result = ShellExecuteW(nullptr, L"open", path.c_str(),
                                           nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32)
        std::cerr << "Failed to open script file (ShellExecute error "
                  << reinterpret_cast<INT_PTR>(result) << "): "
                  << path.string() << '\n';
#else
    std::string filePath = path.string();
    pid_t processId = 0;
#if defined(__APPLE__)
    char opener[] = "open";
#else
    char opener[] = "xdg-open";
#endif
    char* arguments[] = {opener, filePath.data(), nullptr};
    const int spawnResult = posix_spawnp(&processId, opener, nullptr, nullptr,
                                         arguments, environ);
    if (spawnResult != 0)
    {
        std::cerr << "Failed to launch " << opener << " for script file "
                  << path.string() << ": " << std::strerror(spawnResult) << '\n';
        return;
    }

    int status = 0;
    pid_t waitResult;
    do
    {
        waitResult = waitpid(processId, &status, 0);
    } while (waitResult == -1 && errno == EINTR);

    if (waitResult == -1)
        std::cerr << "Failed waiting for " << opener << " to open script file "
                  << path.string() << ": " << std::strerror(errno) << '\n';
    else if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        std::cerr << opener << " failed to open script file: "
                  << path.string() << '\n';
#endif
}

static void DrawScriptComponent(ScriptComponent* component)
{
    if (!component) return;

    const std::string relativePath = ProjectManager::Get().makeProjectRelative(component->scriptPath);
    ImGui::TextDisabled("%s", relativePath.c_str());
    ImGui::SameLine();

    if (ImGui::Button(ICON_MDI_PENCIL))
    {
        OpenScriptFile(ProjectManager::Get().resolveProjectPath(component->scriptPath));
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Open script file");

    if (component->m_isInitialized) {
        ImGui::Separator();
        DrawScriptProperties(component);
    }
}

void RegisterComponentsUI() {
    auto& inspector = ComponentInspector::Get();
    
    inspector.Register<TransformComponent>("Transform", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<TransformComponent*>(c);
        DrawTransformComponent(comp);
    });
    
    inspector.Register<MeshComponent>("Mesh", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<MeshComponent*>(c);
        DrawMeshComponent(comp);
    });
    
    inspector.Register<AnimatorComponent>("Animator", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<AnimatorComponent*>(c);
        if (!comp->m_clips.empty())
        {
            if (!BeginPropertyTable("AnimatorProperties")) return;
            auto& clips = comp->m_clips;
            
            const char* title = comp->m_currentClipIndex == -1 ? "<no selected>" : clips[comp->m_currentClipIndex]->name.c_str();
            
            BeginPropertyRow("Sequence");
            PushComponentDropdownStyle();
            const bool sequenceComboOpen =
                ImGui::BeginCombo("##sequenceCombo", title, ImGuiComboFlags_None);
            PopComponentDropdownStyle();
            if (sequenceComboOpen)
            {
                for (int i = 0; i < clips.size(); ++i)
                {
                    bool is_selected = (comp->m_currentClipIndex == i);
                    
                    if (ImGui::Selectable(clips[i]->name.c_str(), is_selected))
                    {
                        comp->play(i);
                    }
                    
                    if (is_selected) ImGui::SetItemDefaultFocus();
                }
                
                ImGui::EndCombo();
            }
            ImGui::EndTable();
        }
    });
    
    inspector.Register<AudioComponent>("Sound", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<AudioComponent*>(c);
        DrawAudioComponent(comp);
    });
    
    inspector.Register<ScriptComponent>("Script", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<ScriptComponent*>(c);
        DrawScriptComponent(comp);
    });
    
    inspector.Register<MovementComponent>("Movement", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<MovementComponent*>(c);
        if (!BeginPropertyTable("MovementProperties")) return;
        BeginPropertyRow("Walk Speed");
        ImGui::DragFloat("##walkSpeed", &comp->m_forwardspeed, 10.f, 0.0f, 1000.0f, "%.0f");
        ImGui::EndTable();
    });
    
    inspector.Register<ColliderComponent>("Collision", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<ColliderComponent*>(c);
        DrawCollisionComponent(comp);
    });
    
    inspector.Register<RigidbodyComponent>("Rigidbody", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<RigidbodyComponent*>(c);
        DrawRigidbodyComponent(comp);
    });

    inspector.Register<LightComponent>("Light", [](Component *c, InspectorPanel *p) {
          auto *comp = static_cast<LightComponent *>(c);
          DrawLightComponent(comp);
    });

    inspector.Register<CameraComponent>("Camera", [](Component* c, InspectorPanel* p) {
        auto* comp = static_cast<CameraComponent*>(c);
        if (!BeginPropertyTable("CameraProperties")) return;
        BeginPropertyRow("Field of view");
        ImGui::DragFloat("##fov", &comp->fov, 10.f, 30.0f, 100.0f, "%.0f");
        BeginPropertyRow("Camera Stack");
        ImGui::InputScalar("##cameraStack", ImGuiDataType_U32, &comp->cameraStackId);
        BeginPropertyRow("Overlay Camera");
        ImGui::Checkbox("##overlayCamera", &comp->m_isOverlay);
        if (!comp->m_isOverlay)
        {
            BeginPropertyRow("Primary Camera");
            if (ImGui::Button("Make Primary##Camera"))
            {
                if (auto* scene = SceneManager::Get().getActiveScene())
                {
                    scene->setPrimaryCamera(comp);
                }
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(comp->m_isPrimary ? "Primary" : "Secondary");
        }
        DrawBits("Culling Mask", comp->cullingMask);
        BeginPropertyRow("Clear Depth Only");
        ImGui::Checkbox("##clearDepthOnly", &comp->clearDepthOnly);
        BeginPropertyRow("Depth");
        ImGui::DragFloat("##depth", &comp->depth, 1.f, 0.0f, 100.0f, "%.0f");
        ImGui::EndTable();
    });
}
