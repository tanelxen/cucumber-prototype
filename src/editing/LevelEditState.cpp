//
//  LevelEditState.cpp
//  Cucumber
//

#include "LevelEditState.h"

#include "level/Level.h"
#include "editing/LevelEditMesh.h"
#include "editing/LevelEditSession.h"

LevelEditState::LevelEditState(Level& level)
    : m_level(&level)
    , m_mesh(std::make_unique<LevelEditMesh>())
{
    m_mesh->build(level.document);
    m_session = std::make_unique<LevelEditSession>(level.document, [this](const ChangeSet& changes)
    {
        m_changed = true;
        m_mesh->apply(m_level->document, changes);
    });
}

LevelEditState::~LevelEditState() = default;

ILevelMesh& LevelEditState::geometry()
{
    return *m_mesh;
}
