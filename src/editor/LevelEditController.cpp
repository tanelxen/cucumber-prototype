//
//  MapEditController.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 17.11.26.
//

#include "LevelEditController.h"

#include "level/Level.h"
#include "editing/LevelEditSession.h"
#include "editing/LevelEditState.h"
#include "scene/World.h"
#include "scene/SceneManager.h"
#include "LevelFiles.h"

LevelEditController::LevelEditController() = default;

LevelEditController::~LevelEditController()
{
    end();
}

bool LevelEditController::begin(Level* level)
{
    if (!level) return false;
    if (isEditing(level)) return true;
    end();

    if (level->isBaking())
    {
        level->bakeStatus = "Cancel baking first";
        return false;
    }
    auto* scene = SceneManager::Get().getActiveScene();
    if (!scene || scene->getLevel() != level || scene->isSimulationMode()) return false;

    m_edit = std::make_unique<LevelEditState>(*level);
    level->setEditorGeometry(&m_edit->geometry());
    level->bakeStatus = "Editing geometry";
    return true;
}

void LevelEditController::end(Level* level)
{
    if (!m_edit || (level && &m_edit->level() != level)) return;

    Level& editedLevel = m_edit->level();
    if (m_edit->session().history().isDirty()) editedLevel.markDirty();
    const bool geometryChanged = m_edit->changed();
    editedLevel.setEditorGeometry(nullptr);
    m_edit.reset();
    editedLevel.bakeStatus.clear();

    if (geometryChanged) editedLevel.rebuildFromDocument();
}

bool LevelEditController::isEditing(const Level* level) const
{
    return m_edit && &m_edit->level() == level;
}

bool LevelEditController::isDirty(const Level* level) const
{
    return level && (level->isDirty() ||
                     (isEditing(level) && m_edit->session().history().isDirty()));
}

LevelEditSession* LevelEditController::session(Level* level) const
{
    return isEditing(level) ? &m_edit->session() : nullptr;
}

bool LevelEditController::save(Level* level)
{
    if (!level) return false;
    auto* scene = SceneManager::Get().getActiveScene();
    if (!scene || scene->getLevel() != level || scene->m_filePath.empty())
    {
        level->bakeStatus = "Save the scene package before saving level changes";
        return false;
    }
    if (!SceneManager::Get().saveCurrent())
    {
        level->bakeStatus = "Could not save scene package";
        return false;
    }
    level->markSaved();
    if (isEditing(level)) m_edit->session().history().markSaved();
    return true;
}

bool LevelEditController::importAsset(Level* level, const std::filesystem::path& source)
{
    if (!level || isEditing(level)) return false;
    std::string error;
    LevelDocument imported;
    if (!LevelFiles::Import(source, imported, error))
    {
        level->bakeStatus = error;
        return false;
    }
    level->document = std::move(imported);
    level->markDirty();
    return level->rebuildFromDocument();
}

bool LevelEditController::reimportSource(Level* level)
{
    if (!level) return false;
    if (level->document.sourceMap.empty())
    {
        level->bakeStatus = "This level was not imported from a .map";
        return false;
    }
    return importAsset(level, level->document.sourceMap);
}
