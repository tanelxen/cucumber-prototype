//
//  AssetsPanel.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 17.07.26.
//

#include "AssetsPanel.h"
#include "EditorManager.h"

#include "core/ProjectManager.h"
#include "scene/SceneManager.h"
#include "scene/SceneSerializer.h"
#include "scene/World.h"
#include "scene/Entity.h"

#include "TextureLibrary.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <cstring>
#include <iostream>
#include <imgui.h>
#include <imgui_internal.h>

#include "../vendor/stb_image.h"
#include "../vendor/IconsMaterialDesignIcons.h"

namespace
{
constexpr float kAssetCardGap = 8.0f;
constexpr float kAssetCardNameFontScale = 0.80f;
constexpr float kAssetCardTypeFontScale = 0.65f;
constexpr float kAssetCardNameTopPadding = 7.0f;
constexpr float kAssetCardNameTypeGap = 4.0f;
constexpr float kAssetCardBottomPadding = 7.0f;
constexpr float kAssetCardTextSidePadding = 8.0f;
constexpr float kAssetCardCornerRounding = 6.0f;
constexpr float kAssetPreviewInset = 1.0f;
constexpr float kAssetPreviewCornerRounding = 5.0f;
constexpr int kAssetCardMaxNameLines = 3;

bool IsPathWithin(const std::filesystem::path& path, const std::filesystem::path& directory)
{
    auto pathPart = path.begin();
    for (auto directoryPart = directory.begin(); directoryPart != directory.end();
         ++directoryPart, ++pathPart)
    {
        if (pathPart == path.end() || *pathPart != *directoryPart)
            return false;
    }
    return true;
}

void AddCenteredWrappedText(ImDrawList* drawList, ImFont* font, float fontSize,
                            const char* text, const ImVec2& areaMin, const ImVec2& areaMax,
                            ImU32 color, int maxLines)
{
    const float wrapWidth = areaMax.x - areaMin.x;
    const char* textEnd = text + std::strlen(text);
    const char* remaining = text;
    std::vector<std::string> lines;

    while (remaining < textEnd && static_cast<int>(lines.size()) < maxLines)
    {
        while (remaining < textEnd && std::isspace(static_cast<unsigned char>(*remaining)))
            ++remaining;
        if (remaining >= textEnd) break;

        const char* lineEnd = font->CalcWordWrapPosition(fontSize, remaining, textEnd, wrapWidth);
        if (lineEnd <= remaining)
        {
            lineEnd = remaining + 1;
            while (lineEnd < textEnd &&
                   (static_cast<unsigned char>(*lineEnd) & 0xC0) == 0x80)
                ++lineEnd;
        }

        const char* trimmedEnd = lineEnd;
        while (trimmedEnd > remaining &&
               std::isspace(static_cast<unsigned char>(trimmedEnd[-1])))
            --trimmedEnd;
        lines.emplace_back(remaining, trimmedEnd);
        remaining = lineEnd;
    }

    const float lineHeight = fontSize;
    float y = areaMin.y;
    drawList->PushClipRect(areaMin, areaMax, true);
    for (const std::string& line : lines)
    {
        const float lineWidth = font->CalcTextSizeA(
            fontSize, wrapWidth, 0.0f, line.data(), line.data() + line.size()).x;
        const ImVec2 position(areaMin.x + (wrapWidth - lineWidth) * 0.5f, y);
        drawList->AddText(font, fontSize, position, color,
                          line.data(), line.data() + line.size());
        y += lineHeight;
    }
    drawList->PopClipRect();
}

bool SaveDraggedEntityAsPrefab(WorldScene* scene, Entity* entity,
                               const std::filesystem::path& targetDirectory)
{
    if (!scene || !entity) {
        std::cerr << "[AssetsPanel] Cannot save prefab: missing scene or entity.\n";
        return false;
    }
    if (scene->isSimulationMode()) {
        return false;
    }

    const bool belongsToScene = std::any_of(scene->m_entities.begin(), scene->m_entities.end(),
        [entity](const std::unique_ptr<Entity>& candidate) {
            return candidate.get() == entity;
        });
    if (!belongsToScene || entity->isPendingKill()) {
        std::cerr << "[AssetsPanel] Cannot save prefab: dragged entity is no longer in the active scene.\n";
        return false;
    }
    if (entity->isPrefabChild()) {
        std::cerr << "[AssetsPanel] Cannot save a prefab child independently; drag the prefab root instead.\n";
        return false;
    }

    std::string baseName = entity->m_name;
    for (char& character : baseName)
    {
        const unsigned char value = static_cast<unsigned char>(character);
        if (value < 32 || character == '/' || character == '\\' ||
            character == '<' || character == '>' || character == ':' ||
            character == '"' || character == '|' || character == '?' || character == '*') {
            character = '_';
        }
    }
    if (baseName.empty() || baseName == "." || baseName == "..") {
        baseName = "Prefab";
    }

    std::error_code error;
    if (!std::filesystem::is_directory(targetDirectory, error) || error) {
        std::cerr << "[AssetsPanel] Cannot save prefab: target is not a directory: "
                  << targetDirectory << '\n';
        return false;
    }

    std::filesystem::path savePath = targetDirectory / (baseName + ".prefab");
    for (unsigned int suffix = 1; std::filesystem::exists(savePath, error) && !error; ++suffix) {
        savePath = targetDirectory / (baseName + "_" + std::to_string(suffix) + ".prefab");
    }
    if (error) {
        std::cerr << "[AssetsPanel] Cannot find a free prefab filename in: "
                  << targetDirectory << '\n';
        return false;
    }

    if (!SceneSerializer::CreatePrefabFromEntity(scene, entity, savePath.string())) {
        std::cerr << "[AssetsPanel] Failed to save prefab: " << savePath << '\n';
        return false;
    }

    return true;
}

bool AcceptHierarchyEntityDrop(const std::filesystem::path& targetDirectory)
{
    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY"))
    {
        if (!payload->Data || payload->DataSize != sizeof(Entity*)) {
            std::cerr << "[AssetsPanel] Cannot save prefab: invalid hierarchy drag payload.\n";
            return false;
        }
        Entity* entity = *static_cast<Entity* const*>(payload->Data);
        return SaveDraggedEntityAsPrefab(
            SceneManager::Get().getActiveScene(), entity, targetDirectory);
    }
    return false;
}

const char* AssetTypeLabel(AssetType type)
{
    switch (type)
    {
        case AssetType_Folder: return "Folder";
        case AssetType_Texture: return "Texture";
        case AssetType_Mesh: return "3D Model";
        case AssetType_Audio: return "Audio";
        case AssetType_Scene: return "Scene";
        case AssetType_Prefab: return "Prefab";
        case AssetType_Script: return "Script";
        case AssetType_Map: return "Map";
        default: return "File";
    }
}
}

AssetsPanel::AssetsPanel(const std::filesystem::path& rootPath) : EditorPanel(ICON_MDI_FOLDER_STAR " Assets###Assets"), m_rootPath(std::filesystem::absolute(rootPath))
{
    std::memset(m_searchBuffer, 0, sizeof(m_searchBuffer));
    std::memset(m_renameBuffer, 0, sizeof(m_renameBuffer));
    
    m_extensionMap[".png"]  = AssetType_Texture;
    m_extensionMap[".jpg"]  = AssetType_Texture;
    m_extensionMap[".tga"]  = AssetType_Texture;
    m_extensionMap[".glb"]  = AssetType_Mesh;
    m_extensionMap[".gltf"] = AssetType_Mesh;
    m_extensionMap[".wav"]  = AssetType_Audio;
    m_extensionMap[".mp3"]  = AssetType_Audio;
    m_extensionMap[".scene"] = AssetType_Scene;
    m_extensionMap[".json"]  = AssetType_Scene;
    m_extensionMap[".prefab"] = AssetType_Prefab;
    m_extensionMap[".as"]   = AssetType_Script;
    m_extensionMap[".glsl"]  = AssetType_Script;
    m_extensionMap[".map"]  = AssetType_Map;
    
    m_icons[AssetType_Folder]  = loadTextureFromFile("resources/icons/folder.png");
    m_icons[AssetType_Unknown] = loadTextureFromFile("resources/icons/file_unknown.png");
    m_icons[AssetType_Texture] = loadTextureFromFile("resources/icons/file_texture.png");
    m_icons[AssetType_Mesh]    = loadTextureFromFile("resources/icons/file_mesh.png");
    m_icons[AssetType_Audio]   = loadTextureFromFile("resources/icons/file_audio.png");
    m_icons[AssetType_Scene]   = loadTextureFromFile("resources/icons/file_scene.png");
    m_icons[AssetType_Prefab]  = loadTextureFromFile("resources/icons/file_prefab.png");
    m_icons[AssetType_Script]  = loadTextureFromFile("resources/icons/file_script.png");
    
    refresh();
}

void AssetsPanel::setRootPath(const std::filesystem::path& rootPath)
{
    m_rootPath = std::filesystem::absolute(rootPath);
    m_currentDirectory.reset();
    refresh();
}

AssetsPanel::IconTexture AssetsPanel::loadTextureFromFile(const std::filesystem::path& path)
{
    if (!std::filesystem::exists(path)) return {};
    
    int width, height, channels;
    unsigned char* data = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
    
    if (!data) return {};
    
    // Вне зависимости от каналов, запрашиваем 4 (RGBA) через stb_image, поэтому hasAlpha = true
    IconTexture texture;
    texture.handle = RenderDevice::makeTexture(width, height, true, true, data);
    texture.width = width;
    texture.height = height;
    
    stbi_image_free(data);
    return texture;
}

float AssetsPanel::previewSizePixels() const
{
    switch (m_currentSizeSetting)
    {
        case PreviewSize::XS: return 48.0f;
        case PreviewSize::S: return 72.0f;
        case PreviewSize::M: return 96.0f;
        case PreviewSize::L: return 120.0f;
    }
    return 64.0f;
}

AssetType AssetsPanel::getAssetTypeFromExtension(const std::string& extension) const
{
    std::string extLower = extension;
    std::transform(extLower.begin(), extLower.end(), extLower.begin(), ::tolower);
    if (m_extensionMap.contains(extLower)) {
        return m_extensionMap.at(extLower);
    }
    return AssetType_Unknown;
}

void AssetsPanel::draw()
{
    if (!isVisible) return;
    
    m_isHovered = false;
    m_isFocused = false;
    
    ImGui::SetNextWindowSize(ImVec2(900, 500), ImGuiCond_FirstUseEver);
    
    if (!ImGui::Begin(m_name.c_str(), &isVisible, ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar))
    {
        ImGui::End();
        return;
    }
    
    m_isHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows);
    m_isFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    
    handleShortcuts();
    
    if (ImGui::BeginTable("AssetPanelTable", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
    {
        ImGui::TableSetupColumn("Outliner", ImGuiTableColumnFlags_WidthFixed, 250.0f);
        ImGui::TableSetupColumn("DirectoryContent", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();
        
        // 1. Левая панель: Иерархия папок
        ImGui::TableSetColumnIndex(0);
        ImGui::BeginChild("##folders_hierarchy");
        if (m_baseDirectory) {
            renderDirectoryHierarchy(m_baseDirectory);
        }
        ImGui::EndChild();
        
        // 2. Правая панель: Панель навигации и Контент
        ImGui::TableSetColumnIndex(1);
        
        float topBarHeight = 26.0f;
        float bottomBarHeight = 22.0f;
        float contentHeight = ImGui::GetWindowHeight() - topBarHeight - bottomBarHeight - ImGui::GetStyle().WindowPadding.y * 2.0f;
        
        renderTopBar(topBarHeight);
        ImGui::Separator();
        
        ImGui::BeginChild("ScrollingFilesRegion", ImVec2(0, contentHeight));
        renderGridItems();

        const ImVec2 childMin = ImGui::GetWindowPos();
        const ImVec2 childSize = ImGui::GetWindowSize();
        if (ImGui::BeginDragDropTargetCustom(
                ImRect(childMin, ImVec2(childMin.x + childSize.x, childMin.y + childSize.y)),
                ImGui::GetID("CurrentAssetsDirectoryDropTarget")))
        {
            if (AcceptHierarchyEntityDrop(m_rootPath / m_currentDirectory->filePath)) {
                m_refreshAfterPrefabDrop = true;
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::EndChild();
        
        ImGui::EndTable();
    }
    
    ImGui::End();

    if (m_refreshAfterPrefabDrop)
    {
        m_refreshAfterPrefabDrop = false;
        refresh();
    }
}

void AssetsPanel::refresh()
{
    TextureLibrary::Get().refresh();
    
    m_baseDirectory = std::make_shared<DirectoryInfo>();
    m_baseDirectory->filePath = "";
    
    processDirectory(m_rootPath, m_baseDirectory);
    
    if (m_currentDirectory)
    {
        auto found = findDirectoryByPath(m_baseDirectory, m_currentDirectory->filePath);
        m_currentDirectory = found ? found : m_baseDirectory;
    }
    else
    {
        m_currentDirectory = m_baseDirectory;
    }
    
    changeDirectory(m_currentDirectory);
}

// Если вы поддерживаете Windows и хотите фильтровать нативные скрытые файлы Windows:
#if defined(_WIN32)
#include <windows.h>
#endif

void AssetsPanel::processDirectory(const std::filesystem::path& absolutePath, std::shared_ptr<DirectoryInfo>& info)
{
    if (!std::filesystem::exists(absolutePath)) return;
    
    for (const auto& entry : std::filesystem::directory_iterator(absolutePath))
    {
        const auto& path = entry.path();
        std::string filename = path.filename().string();
        
        // 1. Универсальная проверка для macOS/Linux (и файлов вроде .git / .DS_Store на Windows)
        if (filename.empty() || filename[0] == '.' || filename == "as.predefined") continue;
        
        // 2. Специфическая проверка для скрытых файлов Windows (атрибут hidden)
#if defined(_WIN32)
        DWORD attributes = GetFileAttributesW(path.wstring().c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN)) {
            continue; // Пропускаем скрытый файл Windows
        }
#endif
        
        // Если файл/папка прошли проверки, добавляем их в структуру
        if (entry.is_directory())
        {
            if (path.extension() == ".scene")
            {
                info->files.push_back(std::filesystem::relative(path, m_rootPath));
                continue;
            }

            auto subDir = std::make_shared<DirectoryInfo>();
            subDir->filePath = std::filesystem::relative(path, m_rootPath);
            subDir->parent = info;
            
            processDirectory(path, subDir);
            info->subDirectories.push_back(subDir);
        }
        else
        {
            info->files.push_back(std::filesystem::relative(path, m_rootPath));
        }
    }
    
    // Сортировка по алфавиту
    std::sort(info->subDirectories.begin(), info->subDirectories.end(), [](const auto& a, const auto& b) {
        return a->filePath.filename().string() < b->filePath.filename().string();
    });
    std::sort(info->files.begin(), info->files.end());
}

void AssetsPanel::changeDirectory(std::shared_ptr<DirectoryInfo>& directory)
{
    if (!directory) return;
    m_currentItems.clear();
    
    if (std::strlen(m_searchBuffer) == 0)
    {
        for (auto& subdir : directory->subDirectories)
        {
            m_currentItems.push_back({
                BrowserItem::Type::Directory,
                m_rootPath / subdir->filePath,
                subdir->filePath.filename().string(),
                AssetType_Folder
            });
        }
        
        for (auto& file : directory->files)
        {
            m_currentItems.push_back({
                BrowserItem::Type::File,
                m_rootPath / file,
                file.stem().string(),
                getAssetTypeFromExtension(file.extension().string())
            });
        }
    }
    else
    {
        searchRecursive(m_searchBuffer, directory, m_currentItems);
    }
    
    std::sort(m_currentItems.begin(), m_currentItems.end(), [](const BrowserItem& a, const BrowserItem& b) {
        if (a.type != b.type) return a.type == BrowserItem::Type::Directory;
        return a.name < b.name;
    });
    
    m_previousDirectory = directory->parent;
    m_currentDirectory = directory;
    m_selectedPaths.clear();
}

void AssetsPanel::searchRecursive(const std::string& query, const std::shared_ptr<DirectoryInfo>& dir, std::vector<BrowserItem>& results) {
    std::string qLower = query;
    std::transform(qLower.begin(), qLower.end(), qLower.begin(), ::tolower);
    
    for (auto& subdir : dir->subDirectories) {
        std::string name = subdir->filePath.filename().string();
        std::string nameLower = name;
        std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
        
        if (nameLower.find(qLower) != std::string::npos) {
            results.push_back({ BrowserItem::Type::Directory, m_rootPath / subdir->filePath, name });
        }
        searchRecursive(query, subdir, results);
    }
    
    for (auto& file : dir->files) {
        std::string name = file.filename().string();
        std::string nameLower = name;
        std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
        
        if (nameLower.find(qLower) != std::string::npos) {
            results.push_back({
                BrowserItem::Type::File,
                m_rootPath / file,
                name,
                getAssetTypeFromExtension(file.extension().string())
            });
        }
    }
}

void AssetsPanel::renderDirectoryHierarchy(std::shared_ptr<DirectoryInfo>& directory)
{
    std::string name = directory->filePath == "" ? "Assets" : directory->filePath.filename().string();
    
    ImGui::PushID(name.c_str());
    
    bool isCurrent = (directory == m_currentDirectory);
    
    // Храним состояние открытости папки в локальном хранилище ImGui ID
    ImGuiStorage* storage = ImGui::GetStateStorage();
    ImGuiID openID = ImGui::GetID("##is_open");
    bool isOpen = storage->GetBool(openID, directory->filePath == ""); // Корень открыт по умолчанию
    
    // Запоминаем начальную позицию курсора на строке
    ImVec2 startCursorPos = ImGui::GetCursorPos();
    
    // 1. Создаем невидимый Selectable на всю ширину строки.
    // Он отвечает за состояния Hovered, Selected и за кликабельность всей строки.
    ImGuiSelectableFlags selectableFlags = ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap;
    if (ImGui::Selectable("##row_selectable", isCurrent, selectableFlags, ImVec2(0, ImGui::GetFrameHeight()))) {
        m_nextDirectory = m_currentDirectory;
        changeDirectory(directory);
    }
    
    // Прием Drag-n-Drop на всю область строки папки
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_ITEM"))
        {
            AssetDragPayload* info = (AssetDragPayload*)payload->Data;
            
            std::filesystem::path src = info->path;
            std::filesystem::rename(src, m_rootPath / directory->filePath / src.filename());
            refresh();
        }

        if (AcceptHierarchyEntityDrop(m_rootPath / directory->filePath)) {
            m_refreshAfterPrefabDrop = true;
        }

        ImGui::EndDragDropTarget();
    }
    
    // 2. Возвращаем курсор в начало строки, чтобы нарисовать стрелочку и иконку ПОВЕРХ Selectable
    ImGui::SetCursorPos(startCursorPos);
    
    // Включаем режим перекрытия элементов, чтобы клики проходили сквозь текст к Selectable
    ImGui::SetNextItemAllowOverlap();
    
    // 3. Отрисовка стрелочки (только если есть подпапки)
    if (!directory->subDirectories.empty()) {
        ImGuiDir arrowDir = isOpen ? ImGuiDir_Down : ImGuiDir_Right;
        
        // Убираем фоновые цвета у кнопки-стрелочки, чтобы она была прозрачной
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
        
        if (ImGui::ArrowButton("##arrow", arrowDir)) {
            isOpen = !isOpen;
            storage->SetBool(openID, isOpen);
        }
        
        ImGui::PopStyleColor(3); // Обязательно возвращаем стили назад
    }
    else {
        // Смещаем курсор вправо на ширину стрелочки для пустых папок
        ImGui::Dummy(ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()));
    }
    
    ImGui::SameLine();
    ImGui::SetNextItemAllowOverlap();
    
    // 4. Иконка FontAwesome (светло-голубая в стиле macOS)
    const char* iconStr = isOpen ? ICON_MDI_FOLDER_OPEN : ICON_MDI_FOLDER;
    ImVec4 macOsBlue = ImVec4(0.32f, 0.68f, 0.89f, 1.0f);
    ImGui::TextColored(macOsBlue, "%s", iconStr);
    
    ImGui::SameLine();
    ImGui::SetNextItemAllowOverlap();
    
    // 5. Просто выводим текст названия папки
    ImGui::TextUnformatted(name.c_str());
    
    // Переходим к рекурсивному рендеру подпапок, если папка раскрыта стрелочкой
    if (isOpen && !directory->subDirectories.empty()) {
        ImGui::Indent(ImGui::GetFrameHeight()); // Сдвигаем вправо дочернее дерево
        for (auto& child : directory->subDirectories) {
            renderDirectoryHierarchy(child);
        }
        ImGui::Unindent(ImGui::GetFrameHeight());
    }
    
    ImGui::PopID();
}


void AssetsPanel::renderTopBar(float height)
{
    ImGui::BeginChild("##top_bar", ImVec2(0, height));
    
    ImGui::BeginDisabled(!m_previousDirectory);
    if (ImGui::Button(ICON_MDI_ARROW_LEFT))
    {
        m_nextDirectory = m_currentDirectory;
        changeDirectory(m_previousDirectory);
    }
    ImGui::EndDisabled();
    
    ImGui::SameLine();
    
    ImGui::BeginDisabled(!m_nextDirectory || m_nextDirectory == m_currentDirectory);
    if (ImGui::Button(ICON_MDI_ARROW_RIGHT))
    {
        changeDirectory(m_nextDirectory);
    }
    ImGui::EndDisabled();
    
    ImGui::SameLine();
    
    ImGui::SetNextItemWidth(180.0f);
    if (ImGui::InputTextWithHint("##Search", "Search...", m_searchBuffer, sizeof(m_searchBuffer))) {
        changeDirectory(m_currentDirectory);
    }
    
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    
    std::vector<std::shared_ptr<DirectoryInfo>> crumbs;
    auto curr = m_currentDirectory;
    while (curr) {
        crumbs.push_back(curr);
        curr = curr->parent;
    }
    std::reverse(crumbs.begin(), crumbs.end());
    
    for (size_t i = 0; i < crumbs.size(); ++i) {
        std::string name = crumbs[i]->filePath == "" ? "Assets" : crumbs[i]->filePath.filename().string();
        
        if (ImGui::Selectable(name.c_str(), false, 0, ImVec2(ImGui::CalcTextSize(name.c_str()).x, 0))) {
            changeDirectory(crumbs[i]);
        }
        
        if (i < crumbs.size() - 1) {
            ImGui::SameLine();
            ImGui::TextDisabled("/");
            ImGui::SameLine();
        }
    }
    
    // Выравнивание кнопок размеров по правому краю тулбара
    // 4 кнопки по ~30px каждая + отступы между ними = ~130px свободного места справа
    ImGui::SameLine(ImGui::GetWindowWidth() - 120.0f);
    
    struct SizePreset { const char* label; PreviewSize size; };
    const SizePreset presets[] = {
        { "XS", PreviewSize::XS },
        { "S",  PreviewSize::S },
        { "M",  PreviewSize::M },
        { "L",  PreviewSize::L }
    };
    
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2, 0)); // Делаем кнопки плотнее друг к другу
    for (const auto& preset : presets) {
        bool isActive = (m_currentSizeSetting == preset.size);
        
        // Если кнопка активна, подсвечиваем её цветом выделения (как в macOS/Unity)
        if (isActive) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_HeaderActive]);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_HeaderActive]);
        } else {
            // Обычные кнопки слегка приглушаем
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_Button]);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonHovered]);
        }
        
        if (ImGui::Button(preset.label, ImVec2(28.0f, 0.0f))) {
            m_currentSizeSetting = preset.size;
        }
        
        ImGui::PopStyleColor(2);
        
        // Для всех кнопок кроме последней держим их на одной линии
        if (&preset != &presets[3]) {
            ImGui::SameLine();
        }
    }
    ImGui::PopStyleVar();
    
    ImGui::EndChild();
}

void AssetsPanel::renderGridItems()
{
    const float cardGap = kAssetCardGap;
    const float previewSize = previewSizePixels();
    const float cardWidth = previewSize;
    const float imageHeight = previewSize;
    const float nameFontSize = ImGui::GetFontSize() * kAssetCardNameFontScale;
    const float typeFontSize = ImGui::GetFontSize() * kAssetCardTypeFontScale;
    const float cardHeight = imageHeight + kAssetCardNameTopPadding +
                             nameFontSize * kAssetCardMaxNameLines +
                             kAssetCardNameTypeGap + typeFontSize +
                             kAssetCardBottomPadding;
    const float cellSize = cardWidth + cardGap;
    const float panelWidth = ImGui::GetContentRegionAvail().x;
    int columnCount = static_cast<int>((panelWidth + cardGap) / cellSize);
    if (columnCount < 1) columnCount = 1;

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::Columns(columnCount, nullptr, false);
    for (int column = 1; column < columnCount; ++column)
        ImGui::SetColumnOffset(column, column * cellSize);
    
    bool openDeleteModal = false;
    
    if (ImGui::BeginPopupContextWindow("GridEmptyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
    {
        if (ImGui::BeginMenu("New"))
        {
            if (ImGui::MenuItem("Folder"))
            {
                std::filesystem::create_directory(m_rootPath / m_currentDirectory->filePath / "New Folder");
                refresh();
            }
            
            // if (ImGui::MenuItem("Text File"))
            // {
            //     std::ofstream(m_rootPath / m_currentDirectory->filePath / "NewFile.txt");
            //     refresh();
            // }

            const auto scriptsRelativePath = ProjectManager::Get().scriptsPath().lexically_relative(m_rootPath).lexically_normal();
            const auto currentRelativePath = m_currentDirectory
                ? m_currentDirectory->filePath.lexically_normal()
                : std::filesystem::path{};
            const bool isInScriptsDirectory = ProjectManager::Get().hasOpenProject() &&
                !scriptsRelativePath.empty() && !scriptsRelativePath.is_absolute() &&
                IsPathWithin(currentRelativePath, scriptsRelativePath);

            if (isInScriptsDirectory && ImGui::MenuItem("Script"))
            {
                std::memset(m_scriptClassNameBuffer, 0, sizeof(m_scriptClassNameBuffer));
                m_createScriptError.clear();
                m_showCreateScriptDialog = true;
                m_openCreateScriptPopup = true;
            }
            
            ImGui::EndMenu();
        }
        
        if (ImGui::MenuItem("Refresh")) refresh();
        ImGui::EndPopup();
    }
    
    for (auto& item : m_currentItems)
    {
        ImGui::PushID(item.fullPath.string().c_str());
        
        const IconTexture& iconInfo = m_icons.contains(item.assetType)
            ? m_icons.at(item.assetType)
            : m_icons.at(AssetType_Unknown);
        const RenderDevice::handle_t icon = iconInfo.handle;
        
        bool isSelected = std::find(m_selectedPaths.begin(), m_selectedPaths.end(), item.fullPath) != m_selectedPaths.end();
        
        const TextureLibrary::Preview* texturePreview = nullptr;
        if (item.type == BrowserItem::Type::File && item.assetType == AssetType_Texture)
        {
            const std::string textureName = std::filesystem::relative(item.fullPath, m_rootPath).replace_extension().generic_string();
            const TextureLibrary::Preview& preview = TextureLibrary::Get().preview(textureName);
            if (preview.state == TextureLibrary::Preview::State::Ready) texturePreview = &preview;
        }

        const ImVec2 tileMin = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##tile", ImVec2(cardWidth, cardHeight));
        const bool tileHovered = ImGui::IsItemHovered();
        const ImVec2 tileMax(tileMin.x + cardWidth, tileMin.y + cardHeight);
        const float rounding = kAssetCardCornerRounding;
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const bool isFolder = item.type == BrowserItem::Type::Directory;

        if (!isFolder || isSelected || tileHovered)
        {
            const ImU32 cardColor = isSelected
                ? IM_COL32(94, 96, 100, 255)
                : tileHovered ? IM_COL32(70, 72, 76, 255) : IM_COL32(58, 60, 64, 255);
            drawList->AddRectFilled(tileMin, tileMax, cardColor, rounding);
        }

        const ImVec2 imageMin(tileMin.x + kAssetPreviewInset,
                              tileMin.y + kAssetPreviewInset);
        const ImVec2 imageMax(tileMin.x + cardWidth - kAssetPreviewInset,
                              tileMin.y + imageHeight - kAssetPreviewInset);
        const float imageAreaWidth = imageMax.x - imageMin.x;
        const float imageAreaHeight = imageMax.y - imageMin.y;
        ImVec4 browserBackground = ImGui::GetStyle().Colors[ImGuiCol_ChildBg];
        if (browserBackground.w <= 0.0f)
            browserBackground = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
        drawList->AddRectFilled(imageMin, imageMax,
                                isFolder ? ImGui::GetColorU32(browserBackground)
                                         : IM_COL32(25, 26, 29, 255),
                                kAssetPreviewCornerRounding);

        if (texturePreview)
        {
            const float previewAspect = texturePreview->height > 0
                ? static_cast<float>(texturePreview->width) / texturePreview->height
                : 1.0f;
            const float previewWidth = previewAspect >= 1.0f
                ? imageAreaWidth
                : imageAreaHeight * previewAspect;
            const float previewHeight = previewAspect >= 1.0f
                ? imageAreaWidth / previewAspect
                : imageAreaHeight;
            const ImVec2 previewMin(imageMin.x + (imageAreaWidth - previewWidth) * 0.5f,
                                    imageMin.y + (imageAreaHeight - previewHeight) * 0.5f);
            const ImVec2 previewMax(previewMin.x + previewWidth,
                                    previewMin.y + previewHeight);
            drawList->AddImageRounded((ImTextureID)(uintptr_t)texturePreview->handle,
                                      previewMin, previewMax, ImVec2(0, 0), ImVec2(1, 1),
                                      IM_COL32_WHITE, kAssetPreviewCornerRounding);
        }
        else if (icon != 0)
        {
            const ImU32 tint = IM_COL32(255, 255, 255, 255);
            const float iconAspect = iconInfo.height > 0
                ? static_cast<float>(iconInfo.width) / iconInfo.height
                : imageAreaWidth / imageAreaHeight;
            const float iconWidth = iconAspect >= imageAreaWidth / imageAreaHeight
                ? imageAreaWidth
                : imageAreaHeight * iconAspect;
            const float iconHeight = iconAspect >= imageAreaWidth / imageAreaHeight
                ? imageAreaWidth / iconAspect
                : imageAreaHeight;
            const ImVec2 iconMin(imageMin.x + (imageAreaWidth - iconWidth) * 0.5f,
                                 imageMin.y + (imageAreaHeight - iconHeight) * 0.5f);
            const ImVec2 iconMax(iconMin.x + iconWidth, iconMin.y + iconHeight);
            drawList->AddImageRounded((ImTextureID)(uintptr_t)icon, iconMin, iconMax,
                                      ImVec2(0, 0), ImVec2(1, 1), tint,
                                      kAssetPreviewCornerRounding);
        }
        else
        {
            const char* fallback = item.type == BrowserItem::Type::Directory ? "[DIR]" : "[FILE]";
            const ImVec2 textSize = ImGui::CalcTextSize(fallback);
            drawList->AddText(ImVec2(imageMin.x + (imageMax.x - imageMin.x - textSize.x) * 0.5f,
                                     imageMin.y + (imageMax.y - imageMin.y - textSize.y) * 0.5f),
                              IM_COL32(190, 192, 196, 255), fallback);
        }

        // if (!isFolder || isSelected || tileHovered)
        // {
        //     drawList->AddRect(tileMin, tileMax,
        //                       isSelected ? IM_COL32(154, 255, 198, 200)
        //                                  : IM_COL32(255, 255, 255, tileHovered ? 40 : 18),
        //                       rounding);
        // }
        
        // ЛОГИКА 1: Клик по самой ИКОНКЕ (Выделение / Вход в папку)
        if (tileHovered)
        {
            const bool clickedImage = ImGui::GetIO().MousePos.y < tileMin.y + imageHeight;
            if (clickedImage && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                if (item.type == BrowserItem::Type::Directory) {
                    auto found = findDirectoryByPath(m_baseDirectory, std::filesystem::relative(item.fullPath, m_rootPath));
                    if (found) changeDirectory(found);
                }
                else if (item.assetType == AssetType_Scene) {
                    if (!m_manager->openScene(item.fullPath.string())) {
                        std::cerr << "[AssetsPanel] Failed to open scene: " << item.fullPath << '\n';
                    }
                }
                else if (item.assetType == AssetType_Prefab) {
                    if (!m_manager->enterPrefabEditMode(item.fullPath.string())) {
                        std::cerr << "[AssetsPanel] Cannot open prefab for editing: " << item.fullPath << '\n';
                    }
                }
            }
            else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
                const bool clickedName = ImGui::GetIO().MousePos.y >= tileMin.y + imageHeight;
                if (clickedName && isSelected && m_lastClickedPath == item.fullPath) {
                    m_pathToRename = item.fullPath;
                    std::snprintf(m_renameBuffer, sizeof(m_renameBuffer), "%s", item.name.c_str());
                    m_focusRenameInput = true;
                }
                else if (ImGui::GetIO().KeyCtrl) {
                    if (isSelected) m_selectedPaths.erase(std::remove(m_selectedPaths.begin(), m_selectedPaths.end(), item.fullPath), m_selectedPaths.end());
                    else m_selectedPaths.push_back(item.fullPath);
                } else {
                    m_selectedPaths = { item.fullPath };
                }
                m_lastClickedPath = item.fullPath;
            }
        }
        
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
        {
            AssetDragPayload info{};
            info.type = item.assetType;
            const std::string assetPath = item.fullPath.string();
            if (assetPath.size() < sizeof(info.path))
            {
                std::memcpy(info.path, assetPath.c_str(), assetPath.size() + 1);
                ImGui::SetDragDropPayload("ASSET_ITEM", &info, sizeof(AssetDragPayload));
            }
            
            ImGui::Text("%s", item.name.c_str());
            ImGui::EndDragDropSource();
        }
        
        // Прием Drag-n-Drop на всю область строки папки
        if (item.type == BrowserItem::Type::Directory && ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_ITEM"))
            {
                AssetDragPayload* info = (AssetDragPayload*)payload->Data;
                
                std::filesystem::path src = info->path;
                std::filesystem::rename(src, item.fullPath / src.filename());
                refresh();
            }

            if (AcceptHierarchyEntityDrop(item.fullPath)) {
                m_refreshAfterPrefabDrop = true;
            }
            
            ImGui::EndDragDropTarget();
        }
        
        if (ImGui::BeginPopupContextItem("ItemContext"))
        {
            if (!isSelected) m_selectedPaths = { item.fullPath };
            
            if (ImGui::MenuItem("Rename"))
            {
                m_pathToRename = item.fullPath;
                // При начале переименования в буфер пишем ТОЛЬКО имя, без расширения
                std::snprintf(m_renameBuffer, sizeof(m_renameBuffer), "%s", item.name.c_str());
                m_focusRenameInput = true;
            }
            
            if (ImGui::MenuItem("Открыть в Finder")) openInExplorer(item.fullPath);
            ImGui::Separator();
            if (ImGui::MenuItem("Delete")) openDeleteModal = true;
            ImGui::EndPopup();
        }
        
        const float nameTop = tileMin.y + imageHeight + kAssetCardNameTopPadding;
        const float typeTop = tileMax.y - typeFontSize - kAssetCardBottomPadding;
        const ImVec2 nameMin(tileMin.x + kAssetCardTextSidePadding, nameTop);
        const ImVec2 nameMax(tileMax.x - kAssetCardTextSidePadding, isFolder
            ? tileMax.y - kAssetCardBottomPadding
            : std::min(typeTop - kAssetCardNameTypeGap,
                       nameTop + nameFontSize * kAssetCardMaxNameLines));
        const ImVec4 nameClip(nameMin.x, nameMin.y, nameMax.x, nameMax.y);

        if (m_pathToRename == item.fullPath)
        {
            ImGui::SetCursorScreenPos(nameMin);
            ImGui::SetNextItemWidth(cardWidth - 16.0f);
            if (m_focusRenameInput) { ImGui::SetKeyboardFocusHere(); m_focusRenameInput = false; }
            
            bool shouldRename = false;
            if (ImGui::InputText("##rename", m_renameBuffer, sizeof(m_renameBuffer), ImGuiInputTextFlags_EnterReturnsTrue)) {
                shouldRename = true;
            }
            if (!ImGui::IsItemActive() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                shouldRename = true;
            }
            
            if (shouldRename)
            {
                if (std::strlen(m_renameBuffer) > 0 && item.name != m_renameBuffer)
                {
                    std::filesystem::path newPath = item.fullPath.parent_path() / m_renameBuffer;
                    if (item.type == BrowserItem::Type::File) {
                        newPath.replace_extension(item.fullPath.extension());
                    }
                    std::filesystem::rename(item.fullPath, newPath);
                }
                
                m_pathToRename.clear();
                refresh();
            }
        }
        else
        {
            if (isFolder)
            {
                AddCenteredWrappedText(drawList, ImGui::GetFont(), nameFontSize,
                                       item.name.c_str(), nameMin, nameMax,
                                       ImGui::GetColorU32(ImGuiCol_Text),
                                       kAssetCardMaxNameLines);
            }
            else
            {
                drawList->AddText(ImGui::GetFont(), nameFontSize, nameMin,
                                  ImGui::GetColorU32(ImGuiCol_Text), item.name.c_str(),
                                  nullptr, nameMax.x - nameMin.x, &nameClip);
            }
        }

        if (!isFolder)
        {
            drawList->AddText(ImGui::GetFont(), typeFontSize,
                              ImVec2(tileMin.x + 8.0f, typeTop),
                              IM_COL32(157, 165, 176, 255), AssetTypeLabel(item.assetType));
        }

        ImGui::SetCursorScreenPos(ImVec2(tileMin.x, tileMax.y + cardGap));
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        
        ImGui::NextColumn();
        ImGui::PopID();
    }
    
    ImGui::Columns(1);
    ImGui::PopStyleVar();
    
    renderCreateScriptDialog();
    if (openDeleteModal) ImGui::OpenPopup("Delete Items?");
    renderDeleteDialog();
}

void AssetsPanel::renderCreateScriptDialog()
{
    if (!m_showCreateScriptDialog) return;

    if (m_openCreateScriptPopup)
    {
        ImGui::OpenPopup("Create Script");
        m_openCreateScriptPopup = false;
    }

    ImGui::SetNextWindowSize(ImVec2(0.0f, 0.0f), ImGuiCond_Appearing);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::GetStyle().Colors[ImGuiCol_WindowBg]);

    ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::BeginPopupModal("Create Script", &m_showCreateScriptDialog, flags))
    {
        ImGui::PopStyleColor();
        return;
    }
    ImGui::PopStyleColor();

    ImGui::TextWrapped("Create an EntityScript in the current scripts folder:");
    ImGui::Spacing();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Class name:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputText("##ClassName", m_scriptClassNameBuffer, sizeof(m_scriptClassNameBuffer));

    if (!m_createScriptError.empty())
    {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", m_createScriptError.c_str());
    }

    ImGui::Spacing();
    if (ImGui::Button("Create", ImVec2(120.0f, 0.0f)))
    {
        const std::string className = m_scriptClassNameBuffer;
        const bool validStart = !className.empty() &&
            (std::isalpha(static_cast<unsigned char>(className.front())) ||
             className.front() == '_');
        const bool validRemainder = std::all_of(
            className.begin(), className.end(), [](unsigned char character)
            {
                return std::isalnum(character) || character == '_';
            });

        if (!validStart || !validRemainder)
        {
            m_createScriptError = "Class name must start with a letter or underscore and contain only letters, digits, and underscores.";
        }
        else
        {
            const auto scriptsRelativePath =
                ProjectManager::Get().scriptsPath().lexically_relative(m_rootPath).lexically_normal();
            const auto currentRelativePath = m_currentDirectory
                ? m_currentDirectory->filePath.lexically_normal()
                : std::filesystem::path{};
            if (!ProjectManager::Get().hasOpenProject() || scriptsRelativePath.empty() ||
                scriptsRelativePath.is_absolute() ||
                !IsPathWithin(currentRelativePath, scriptsRelativePath))
            {
                m_createScriptError = "Scripts can only be created inside assets/scripts.";
                ImGui::EndPopup();
                return;
            }

            const std::filesystem::path targetDirectory = m_rootPath / currentRelativePath;
            const std::filesystem::path scriptPath = targetDirectory / (className + ".as");
            std::error_code filesystemError;
            const bool scriptExists = std::filesystem::exists(scriptPath, filesystemError);
            if (filesystemError)
            {
                m_createScriptError =
                    "Could not check the script path: " + filesystemError.message();
            }
            else if (scriptExists)
            {
                m_createScriptError = "A script with this name already exists.";
            }
            else
            {
                std::ofstream scriptFile(scriptPath, std::ios::out | std::ios::trunc);
                if (!scriptFile)
                {
                    m_createScriptError = "Could not create the script file.";
                }
                else
                {
                    scriptFile << "class " << className << " : EntityScript\n"
                               << "{\n"
                               << "    void start()\n"
                               << "    {\n"
                               << "    }\n\n"
                               << "    void update(float dt)\n"
                               << "    {\n"
                               << "    }\n"
                               << "}\n";
                    scriptFile.close();
                    if (!scriptFile)
                    {
                        m_createScriptError = "Failed while writing the script file.";
                    }
                    else
                    {
                        refresh();
                        m_showCreateScriptDialog = false;
                        ImGui::CloseCurrentPopup();
                    }
                }
            }
        }
    }

    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f)))
    {
        m_showCreateScriptDialog = false;
        m_createScriptError.clear();
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}


void AssetsPanel::renderDeleteDialog()
{
    if (ImGui::BeginPopupModal("Delete Items?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("Are you sure you want to delete %d selected items?", (int)m_selectedPaths.size());
        
        if (ImGui::Button("Yes", ImVec2(120, 0)))
        {
            for (const auto& path : m_selectedPaths) {
                std::filesystem::remove_all(path);
            }
            
            m_selectedPaths.clear();
            refresh();
            ImGui::CloseCurrentPopup();
        }
        
        ImGui::SameLine();
        
        if (ImGui::Button("No", ImVec2(120, 0)))
        {
            ImGui::CloseCurrentPopup();
        }
        
        ImGui::EndPopup();
    }
}

void AssetsPanel::handleShortcuts()
{
    if (!m_isFocused) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Delete) && !m_selectedPaths.empty() && m_pathToRename.empty()) {
        ImGui::OpenPopup("Delete Items?");
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        m_selectedPaths.clear();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F5)) {
        refresh();
    }
}

std::shared_ptr<AssetsPanel::DirectoryInfo> AssetsPanel::findDirectoryByPath(const std::shared_ptr<DirectoryInfo>& root, const std::filesystem::path& path)
{
    if (root->filePath == path) return root;
    for (auto& subdir : root->subDirectories) {
        auto found = findDirectoryByPath(subdir, path);
        if (found) return found;
    }
    return nullptr;
}

void AssetsPanel::openInExplorer(const std::filesystem::path& path)
{
#if defined(__APPLE__)
    std::string command = "open \"" + path.string() + "\"";
    std::system(command.c_str());
#elif defined(_WIN32)
    std::string command = "explorer /select,\"" + path.string() + "\"";
    std::system(command.c_str());
#endif
}
