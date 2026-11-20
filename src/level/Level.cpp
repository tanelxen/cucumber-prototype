//
//  Level.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 21.10.26.
//

#include "Level.h"
#include "scene/World.h"

#include "lightmap/BakeLights.h"
#include "level/LevelMesh.h"

Level::Level(WorldScene& scene)
    : lightmap(bakeStatus)
    , m_scene(&scene)
{
}

Level::~Level() = default;

std::filesystem::path Level::lightmapCachePath() const
{
    if (!m_scene || m_scene->m_filePath.empty()) return {};
    return std::filesystem::path(m_scene->m_filePath) / "lightmap.bin";
}

// --- Меш, физика, лайтмапа ---

bool Level::rebuildFromDocument()
{
    return rebuildMesh() && m_physics.rebuild(document);
}

bool Level::rebuildMesh()
{
    if (document.solids.empty())
    {
        mesh.reset();
        lightmap.attach(nullptr, lightmapCachePath(), 1);
        return true;
    }

    auto newMesh = std::make_shared<LevelMesh>();
    LightmapUnwrapSettings unwrap;
    unwrap.texelsPerUnit = lightmapTexelsPerUnit;
    if (!newMesh->buildFromLevel(document, unwrap)) { bakeStatus = "Level mesh build failed"; return false; }

    mesh = std::move(newMesh);
    m_lightmapPadding = unwrap.padding;
    bakeStatus.clear();
    lightmap.attach(mesh, lightmapCachePath(), unwrap.padding);
    return true;
}

void Level::refreshLightmapCache()
{
    lightmap.attach(mesh, lightmapCachePath(), m_lightmapPadding);
}

bool Level::rebuildLightmapUVs()
{
    if (document.solids.empty()) { bakeStatus = "Cannot rebuild lightmap UVs: no level is loaded"; return false; }
    if (!rebuildFromDocument()) return false;

    markDirty();
    bakeStatus = "Lightmap UVs rebuilt; bake lighting again";
    return true;
}

bool Level::bakeLighting()
{
    if (!mesh || !m_scene || m_scene->m_filePath.empty())
    {
        bakeStatus = "Save the scene package before baking lighting";
        return false;
    }

    return lightmap.startBake(CollectBakeLights(*m_scene));
}

bool Level::removeLightmap()
{
    return lightmap.removeCache();
}

bool Level::isLightmapOutdated() const
{
    // FIXME: надо кешировать
    if (!mesh || !m_scene) return false;
    return lightmap.isOutdated(CollectBakeLights(*m_scene));
}

const ILevelMesh* Level::renderGeometry() const
{
    return m_editorGeometry ? m_editorGeometry : mesh.get();
}
