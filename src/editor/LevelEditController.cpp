//
//  MapEditController.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 17.11.26.
//

#include "LevelEditController.h"

#include "components/LevelComponent.h"
#include "editing/LevelEditSession.h"
#include "editing/LevelEditState.h"
#include "scene/Entity.h"
#include "scene/World.h"
#include "LevelFiles.h"

LevelEditController::LevelEditController() = default;

LevelEditController::~LevelEditController()
{
    end();
}

bool LevelEditController::begin(LevelComponent* map)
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
    if (map->path == LevelComponent::kNoMap)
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

void LevelEditController::end(LevelComponent* map)
{
    if (!m_edit || (map && &m_edit->map() != map)) return;

    LevelComponent& editedMap = m_edit->map();
    if (m_edit->session().history().isDirty()) editedMap.markLevelDirty();
    const bool geometryChanged = m_edit->changed();
    editedMap.setEditorGeometry(nullptr);
    m_edit.reset();
    editedMap.bakeStatus.clear();

    if (geometryChanged) editedMap.rebuildFromDocument();
}

bool LevelEditController::isEditing(const LevelComponent* map) const
{
    return m_edit && &m_edit->map() == map;
}

bool LevelEditController::isDirty(const LevelComponent* map) const
{
    return map && (map->isLevelDirty() ||
                   (isEditing(map) && m_edit->session().history().isDirty()));
}

LevelEditSession* LevelEditController::session(LevelComponent* map) const
{
    return isEditing(map) ? &m_edit->session() : nullptr;
}

bool LevelEditController::save(LevelComponent* map)
{
    if (!map || !map->saveLevel()) return false;
    if (isEditing(map)) m_edit->session().history().markSaved();
    return true;
}

bool LevelEditController::importAsset(LevelComponent* map, const std::filesystem::path& source, bool overwrite)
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

bool LevelEditController::reimportSource(LevelComponent* map)
{
    if (!map) return false;
    if (map->level.sourceMap.empty())
    {
        map->bakeStatus = "This level was not imported from a .map";
        return false;
    }
    return importAsset(map, map->level.sourceMap, true);
}
