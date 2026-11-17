//
//  TrenchBroomMapComponent.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 21.10.26.
//

#include "MapComponent.h"
#include "scene/Entity.h"
#include "core/ProjectManager.h"
#include "scene/World.h"

#include "lightmap/BakeLights.h"
#include "level/MapMesh.h"
#include "level/LevelDocumentIO.h"

#include <string_view>

MapComponent::~MapComponent() = default;   // тело физики и состояние правки освобождают свои деструкторы

// --- Сериализация компонента ---

void MapComponent::save(nlohmann::json& j) const
{
    j["source_map"] = path;
    j["lightmap_texels_per_unit"] = lightmapTexelsPerUnit;
}

void MapComponent::load(const nlohmann::json& j)
{
    if (j.contains("source_map"))
    {
        path = j.at("source_map");
    }
    if (j.contains("lightmap_texels_per_unit"))
    {
        lightmapTexelsPerUnit = j.at("lightmap_texels_per_unit");
    }
}

// --- Файлы ---

bool MapComponent::loadLevel(const std::filesystem::path& filepath)
{
    LevelDocument loaded;
    std::string error;
    if (!LevelDocumentIO::Load(ProjectManager::Get().assetsPath() / filepath, loaded, error))
    {
        bakeStatus = "Level load failed: " + error;
        return false;
    }

    path = filepath.string();
    level = std::move(loaded);

    if (!rebuildFromDocument()) return false;

    return true;
}

bool MapComponent::saveLevel()
{
    constexpr std::string_view extension = ".cmap.json";
    if (path.size() < extension.size() ||
        path.compare(path.size() - extension.size(), extension.size(), extension) != 0)
    {
        bakeStatus = "Nothing to save: no .cmap.json is loaded";
        return false;
    }

    std::string error;
    if (!LevelDocumentIO::Save(ProjectManager::Get().assetsPath() / path, level, error))
    {
        bakeStatus = "Save failed: " + error;
        return false;
    }

    m_levelDirty = false;

    return true;
}

std::filesystem::path MapComponent::lightmapCachePath() const
{
    return ProjectManager::Get().assetsPath() / (path + ".lightmap");
}

// --- Меш, физика, лайтмапа ---

bool MapComponent::rebuildFromDocument()
{
    return rebuildMesh() && m_physics.rebuild(level, owner, this);
}

bool MapComponent::rebuildMesh()
{
    if (level.solids.empty())
    {
        mesh.reset();
        lightmap.attach(nullptr, lightmapCachePath(), 1);
        return true;
    }

    auto newMesh = std::make_shared<MapMesh>();
    LightmapUnwrapSettings unwrap;
    unwrap.texelsPerUnit = lightmapTexelsPerUnit;
    if (!newMesh->buildFromLevel(level, unwrap)) { bakeStatus = "Map mesh build failed"; return false; }

    mesh = std::move(newMesh);
    bakeStatus.clear();
    lightmap.attach(mesh, lightmapCachePath(), unwrap.padding);
    return true;
}

bool MapComponent::rebuildLightmapUVs()
{
    if (level.solids.empty()) { bakeStatus = "Cannot rebuild lightmap UVs: no level is loaded"; return false; }
    if (!rebuildFromDocument()) return false;

    bakeStatus = "Lightmap UVs rebuilt; bake lighting again";
    return true;
}

bool MapComponent::bakeLighting()
{
    if (!mesh || !owner || !owner->scene)
    {
        bakeStatus = "Cannot bake lighting: map is not loaded into a scene";
        return false;
    }

    return lightmap.startBake(CollectBakeLights(*owner->scene));
}

bool MapComponent::isLightmapOutdated() const
{
    // FIXME: надо кешировать
    if (!mesh || !owner || !owner->scene) return false;
    return lightmap.isOutdated(CollectBakeLights(*owner->scene));
}

const ISurfaceGeometry* MapComponent::renderGeometry() const
{
    return m_editorGeometry ? m_editorGeometry : mesh.get();
}
