//
//  ViewportPanel.hpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 17.07.26.
//

#pragma once

#include "EditorPanel.h"
#include "AssetsPanel.h"
#include "TexturingInspector.h"

class Entity;
struct ImVec2;
struct AssetDragPayload;

class InspectorPanel: public EditorPanel
{
public:
    InspectorPanel();
    ~InspectorPanel() = default;
    
    void setEntity(Entity* entity);
    void setLevelSelected(bool selected) { m_levelSelected = selected; }
    void draw() override;
    
private:
    Entity* m_entity = nullptr;
    bool m_levelSelected = false;
    TexturingInspector m_texturingInspector;
    
    void DrawInspector(Entity* selectedEntity);
    void DrawNormalEntityComponents(Entity* entity);
    void DrawPrefabInstanceInspector(Entity* prefabRoot);
    
    struct AssetDragResult {
        bool success = false;
        AssetDragPayload payload;
    };
    
    AssetDragResult RenderAssetDropZone(const char* str_id, const ImVec2& size, float targetLineY, uint32_t allowedTypes);
    void ProcessAssetInInspector(AssetDragPayload* data);
};
