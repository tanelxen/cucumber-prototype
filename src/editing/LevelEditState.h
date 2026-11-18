//
//  LevelEditState.h
//  Cucumber
//
//  Всё, что существует, пока уровень в режиме правки: сессия редактора (инструменты, история) и меш на GPU
//  с инкрементальными обновлениями.
//

#pragma once

#include "level/ILevelMesh.h"

#include <memory>

class Level;
class LevelEditSession;
class LevelEditMesh;

class LevelEditState
{
public:
    // The level and its document must outlive the edit state.
    explicit LevelEditState(Level& level);
    ~LevelEditState();

    // Колбэк сессии захватывает this
    LevelEditState(const LevelEditState&) = delete;
    LevelEditState& operator=(const LevelEditState&) = delete;

    LevelEditSession& session() { return *m_session; }
    ILevelMesh& geometry();
    Level& level() const { return *m_level; }

    // Геометрия менялась с момента создания: при выходе из правки нужно пересобрать запечённый меш и физику
    bool changed() const { return m_changed; }

private:
    bool m_changed = false;
    Level* m_level = nullptr;
    std::unique_ptr<LevelEditMesh> m_mesh;
    std::unique_ptr<LevelEditSession> m_session;   // объявим последним: его колбэк использует меш (уничтожается первым)
};
