//
//  MapEditController.h
//  Cucumber
//
//  Управляет процессом редактирования статичной геометрии уровня
//
//  Created by Fedor Artemenkov on 17.11.26.
//

#pragma once

#include <filesystem>
#include <memory>

class Level;
class LevelEditSession;
class LevelEditState;

class LevelEditController
{
public:
    LevelEditController();
    ~LevelEditController();

    LevelEditController(const LevelEditController&) = delete;
    LevelEditController& operator=(const LevelEditController&) = delete;

    bool begin(Level* level);
    void end(Level* level = nullptr);
    bool isEditing(const Level* level) const;
    bool isDirty(const Level* level) const;
    LevelEditSession* session(Level* level) const;
    bool save(Level* level);
    bool importAsset(Level* level, const std::filesystem::path& source);
    bool reimportSource(Level* level);

private:
    std::unique_ptr<LevelEditState> m_edit;
};
