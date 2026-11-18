//
//  LevelComponent.h
//  Cucumber
//
//  Created by Fedor Artemenkov on 21.10.26.
//

#pragma once

#include "Component.h"

#include "lightmap/LightmapController.h"
#include "physics/LevelPhysicsBody.h"
#include "level/LevelDocument.h"
#include "level/ILevelMesh.h"

#include <filesystem>
#include <memory>
#include <string>

class LevelMesh;

struct LevelComponent : public Component
{
    ~LevelComponent();

    const std::string getTypeName() const override { return "LevelComponent"; }

    void save(nlohmann::json& j) const override;
    void load(const nlohmann::json& j) override;

    // --- Лайтмапа ---
    bool bakeLighting();                            // запускает фоновый бейк и сразу возвращается
    void cancelBake()          { lightmap.cancel(); }
    bool isBaking() const      { return lightmap.isBaking(); }
    float bakeProgress() const { return lightmap.progress(); }
    bool isLightmapOutdated() const;
    bool rebuildLightmapUVs();      // из level, файл не читается

    // --- Runtime level document I/O (.cmap.json) ---
    bool loadLevel(const std::filesystem::path& filepath);
    bool saveLevel();

    // Меш + физика из level; вызывать после правок документа
    bool rebuildFromDocument();

    // level содержит документ, используемый рендером и физикой
    LevelDocument level;

    // Editor may temporarily provide alternate geometry without coupling this component to editor types.
    const ILevelMesh* renderGeometry() const;
    void setEditorGeometry(const ILevelMesh* geometry) { m_editorGeometry = geometry; }
    void markLevelDirty() { m_levelDirty = true; }
    bool isLevelDirty() const { return m_levelDirty; }

    static constexpr const char* kNoMap = "<no map>";   // путь пустого компонента, у которого нет уровня

    std::string path = kNoMap;
    float lightmapTexelsPerUnit = 1.0f / 8.0f;

    std::string bakeStatus;
    LightmapController lightmap{bakeStatus};

    std::shared_ptr<LevelMesh> mesh;

private:
    bool rebuildMesh();
    std::filesystem::path lightmapCachePath() const;

    LevelPhysicsBody m_physics;
    const ILevelMesh* m_editorGeometry = nullptr;

    bool m_levelDirty = false;
};
