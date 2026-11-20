//
//  Level.h
//  Cucumber
//

#pragma once

#include "lightmap/LightmapController.h"
#include "physics/LevelPhysicsBody.h"
#include "level/LevelDocument.h"
#include "level/ILevelMesh.h"

#include <filesystem>
#include <memory>
#include <string>

class LevelMesh;
class WorldScene;

class Level
{
public:
    explicit Level(WorldScene& scene);
    ~Level();

    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    bool bakeLighting();
    bool removeLightmap();
    void cancelBake()          { lightmap.cancel(); }
    bool isBaking() const      { return lightmap.isBaking(); }
    float bakeProgress() const { return lightmap.progress(); }
    bool isLightmapOutdated() const;
    bool rebuildLightmapUVs();
    bool rebuildFromDocument();
    void refreshLightmapCache();

    LevelDocument document;
    float lightmapTexelsPerUnit = 1.0f / 8.0f;

    const ILevelMesh* renderGeometry() const;
    void setEditorGeometry(const ILevelMesh* geometry) { m_editorGeometry = geometry; }
    void markDirty() { m_levelDirty = true; }
    void markSaved() { m_levelDirty = false; }
    bool isDirty() const { return m_levelDirty; }

    std::string bakeStatus;
    LightmapController lightmap;
    std::shared_ptr<LevelMesh> mesh;

private:
    bool rebuildMesh();
    std::filesystem::path lightmapCachePath() const;

    WorldScene* m_scene = nullptr;
    LevelPhysicsBody m_physics;
    const ILevelMesh* m_editorGeometry = nullptr;
    int m_lightmapPadding = 2;
    bool m_levelDirty = false;
};
