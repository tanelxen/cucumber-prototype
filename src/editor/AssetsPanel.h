//
//  AssetsPanel.hpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 17.07.26.
//

#pragma once

#include "EditorPanel.h"
#include "renderer/RenderDevice.h"

#include <string>
#include <vector>
#include <filesystem>
#include <map>
#include <memory>

enum AssetType: uint32_t {
    AssetType_None        = 0,
    AssetType_Folder      = 1 << 0,
    AssetType_Unknown     = 1 << 1,
    AssetType_Texture     = 1 << 2,
    AssetType_Mesh        = 1 << 3,
    AssetType_Audio       = 1 << 4,
    AssetType_Scene       = 1 << 5,
    AssetType_Prefab      = 1 << 6,
    AssetType_Script      = 1 << 7,
    AssetType_Map         = 1 << 8,
};

struct AssetDragPayload {
    AssetType type;
    char path[256];
};

class AssetsPanel : public EditorPanel
{
public:
    struct DirectoryInfo {
        std::filesystem::path filePath; // Относительный путь от корня проекта
        std::shared_ptr<DirectoryInfo> parent = nullptr;
        std::vector<std::shared_ptr<DirectoryInfo>> subDirectories;
        std::vector<std::filesystem::path> files;
    };
    
    struct BrowserItem {
        enum class Type { Directory, File } type;
        std::filesystem::path fullPath;
        std::string name;
        AssetType assetType;
    };
    
    AssetsPanel(const std::filesystem::path& rootPath = "assets");
    virtual ~AssetsPanel() = default;
    
    virtual void draw() override;
    void refresh();
    void setRootPath(const std::filesystem::path& rootPath);
    
private:
    struct IconTexture {
        RenderDevice::handle_t handle = 0;
        int width = 0;
        int height = 0;
    };

    void processDirectory(const std::filesystem::path& absolutePath, std::shared_ptr<DirectoryInfo>& info);
    void changeDirectory(std::shared_ptr<DirectoryInfo>& directory);
    void searchRecursive(const std::string& query, const std::shared_ptr<DirectoryInfo>& dir, std::vector<BrowserItem>& results);
    
    void renderDirectoryHierarchy(std::shared_ptr<DirectoryInfo>& directory);
    void renderTopBar(float height);
    void renderGridItems();
    void renderCreateScriptDialog();
    void renderDeleteDialog();
    void handleShortcuts();
    
    IconTexture loadTextureFromFile(const std::filesystem::path& path);
    std::shared_ptr<DirectoryInfo> findDirectoryByPath(const std::shared_ptr<DirectoryInfo>& root, const std::filesystem::path& path);
    AssetType getAssetTypeFromExtension(const std::string& extension) const;
    
private:
    std::filesystem::path m_rootPath;
    std::shared_ptr<DirectoryInfo> m_baseDirectory = nullptr;
    std::shared_ptr<DirectoryInfo> m_currentDirectory = nullptr;
    
    std::shared_ptr<DirectoryInfo> m_nextDirectory = nullptr;
    std::shared_ptr<DirectoryInfo> m_previousDirectory = nullptr;
    
    std::vector<BrowserItem> m_currentItems;
    std::vector<std::filesystem::path> m_selectedPaths;
    
    std::filesystem::path m_pathToRename;
    char m_renameBuffer[256];
    char m_searchBuffer[128];
    char m_scriptClassNameBuffer[128] = {};
    std::string m_createScriptError;
    
    // Хендлы текстур-иконок
    std::map<AssetType, IconTexture> m_icons;
    std::map<std::string, AssetType> m_extensionMap;
    
    bool m_isHovered = false;
    bool m_isFocused = false;
    bool m_openCreateScriptPopup = false;
    bool m_refreshAfterPrefabDrop = false;
    
    enum class PreviewSize {
        XS = 0,
        S,
        M,
        L
    };
    
    float previewSizePixels() const;

    PreviewSize m_currentSizeSetting = PreviewSize::M;
    
private:
    // Переменные для Finder-style переименования
    std::filesystem::path m_lastClickedPath;
    float m_lastClickTime = 0.0f;
    bool m_focusRenameInput = false;
    bool m_showCreateScriptDialog = false;
    
    // Метод для нативного вызова Finder / Проводника
    void openInExplorer(const std::filesystem::path& path);
};
