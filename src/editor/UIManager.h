//
//  UIManager.hpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 08.08.26.
//

#pragma once

#include "renderer/IViewProvider.h"
#include "level/LevelWireframe.h"

#include <vector>
#include <filesystem>
#include <string>
#include <memory>
#include <glm/glm.hpp>

class EditorPanel;
class ViewportPanel;
class InspectorPanel;
class AssetsPanel;
class HierarchyPanel;
class EditorCamera;
class TexturingPanel;
class TextureBrowserPanel;

class WorldScene;
struct ViewDesc;

class Material;
class Entity;
struct MapComponent;
class LevelEditSession;
class LevelEditState;

class UIManager : public IViewProvider
{
public:
    UIManager();
    ~UIManager();
    
    void init(struct GLFWwindow* window);
    
    void setEntity(Entity* entity);
    void setMaterial(Material* material);
    void drawEntityCreationMenu(WorldScene& scene, const glm::vec3& position);
    bool beginMapEdit(MapComponent* map);
    void endMapEdit(MapComponent* map = nullptr);
    bool isMapEditing(const MapComponent* map) const;
    bool isMapDirty(const MapComponent* map) const;
    LevelEditSession* mapEditSession(MapComponent* map) const;
    bool saveMapLevel(MapComponent* map);
    bool importMapAsset(MapComponent* map, const std::filesystem::path& source, bool overwrite = false);
    bool reimportMapSource(MapComponent* map);
    
    void showTextureBrowser();
    
    void startFrame();
    void update(float dt);
    void draw();
    EditorCamera& editorCamera();
    void resetEditorCamera();
    
    ViewportPanel* m_pViewportPanel;
    
    void collectViews(WorldScene& scene, std::vector<ViewDesc>& out) override;
    
    float gridSize = 16.0f;
    
private:
    InspectorPanel* m_pInspectorPanel;
    AssetsPanel* m_pAssetsPanel;
    HierarchyPanel* m_pHierarchyPanel;
    TexturingPanel* m_pTexturingPanel;
    TextureBrowserPanel* m_pTextureBrowserPanel;
    
private:
    void drawMenuBar();
    void drawPanels();
    void drawProjectLauncher();
    bool openProjectPath(const std::filesystem::path& path);
    
    std::vector<ViewportPanel*> m_viewportPanels;
    std::vector<EditorPanel*> m_panels;
    
    bool m_showProjectLauncher = true;
    char m_projectNameBuffer[128] = "MyProject";
    char m_projectLocationBuffer[1024] = {};
    std::string m_projectError;
    
    LevelWireframe m_levelWireframe;
    std::unique_ptr<LevelEditState> m_levelEdit;
};

inline UIManager* g_UIManager;
