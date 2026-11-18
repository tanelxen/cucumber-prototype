//
//  LevelEditState.cpp
//  Cucumber
//

#include "LevelEditState.h"

#include "components/LevelComponent.h"
#include "editing/LevelEditMesh.h"
#include "editing/LevelEditSession.h"

LevelEditState::LevelEditState(LevelComponent& map)
    : m_map(&map)
    , m_mesh(std::make_unique<LevelEditMesh>())
{
    m_mesh->build(map.level);
    m_session = std::make_unique<LevelEditSession>(map.level, [this](const ChangeSet& changes)
    {
        m_changed = true;
        m_mesh->apply(m_map->level, changes);
    });
}

LevelEditState::~LevelEditState() = default;

ILevelMesh& LevelEditState::geometry()
{
    return *m_mesh;
}
