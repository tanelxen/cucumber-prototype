//
//  MapEditController.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 17.11.26.
//

#include "MapEditController.h"

#include "components/MapComponent.h"
#include "editing/LevelEditSession.h"
#include "editing/LevelEditState.h"
#include "scene/Entity.h"
#include "scene/World.h"
#include "LevelFiles.h"

MapEditController::MapEditController() = default;

MapEditController::~MapEditController()
{
    end();
}

bool MapEditController::begin(MapComponent* map)
{
    if (!map) return false;
    if (isEditing(map)) return true;
    end();

    if (map->isBaking())
    {
        map->bakeStatus = "Cancel baking first";
        return false;
    }
    if (map->owner && map->owner->scene && map->owner->scene->isSimulationMode()) return false;
    if (map->path == MapComponent::kNoMap)
    {
        const auto path = LevelFiles::NextUntitledPath();
        std::string error;
        if (!LevelFiles::CreateEmpty(path, error))
        {
            map->bakeStatus = error;
            return false;
        }
        if (!map->loadLevel(path)) return false;
    }

    m_edit = std::make_unique<LevelEditState>(*map);
    map->setEditorGeometry(&m_edit->geometry());
    map->bakeStatus = "Editing geometry";
    return true;
}

void MapEditController::end(MapComponent* map)
{
    if (!m_edit || (map && &m_edit->map() != map)) return;

    MapComponent& editedMap = m_edit->map();
    if (m_edit->session().history().isDirty()) editedMap.markLevelDirty();
    const bool geometryChanged = m_edit->changed();
    editedMap.setEditorGeometry(nullptr);
    m_edit.reset();
    editedMap.bakeStatus.clear();

    if (geometryChanged) editedMap.rebuildFromDocument();
}

bool MapEditController::isEditing(const MapComponent* map) const
{
    return m_edit && &m_edit->map() == map;
}

bool MapEditController::isDirty(const MapComponent* map) const
{
    return map && (map->isLevelDirty() ||
                   (isEditing(map) && m_edit->session().history().isDirty()));
}

LevelEditSession* MapEditController::session(MapComponent* map) const
{
    return isEditing(map) ? &m_edit->session() : nullptr;
}

bool MapEditController::save(MapComponent* map)
{
    if (!map || !map->saveLevel()) return false;
    if (isEditing(map)) m_edit->session().history().markSaved();
    return true;
}

bool MapEditController::importAsset(MapComponent* map, const std::filesystem::path& source, bool overwrite)
{
    if (!map || isEditing(map)) return false;
    std::filesystem::path levelPath;
    std::string error;
    if (!LevelFiles::Import(source, overwrite, levelPath, error))
    {
        map->bakeStatus = error;
        return false;
    }
    return map->loadLevel(levelPath);
}

bool MapEditController::reimportSource(MapComponent* map)
{
    if (!map) return false;
    if (map->level.sourceMap.empty())
    {
        map->bakeStatus = "This level was not imported from a .map";
        return false;
    }
    return importAsset(map, map->level.sourceMap, true);
}
