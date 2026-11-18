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

struct LevelComponent;
class LevelEditSession;
class LevelEditState;

class LevelEditController
{
public:
    LevelEditController();
    ~LevelEditController();

    LevelEditController(const LevelEditController&) = delete;
    LevelEditController& operator=(const LevelEditController&) = delete;

    bool begin(LevelComponent* map);
    void end(LevelComponent* map = nullptr);
    bool isEditing(const LevelComponent* map) const;
    bool isDirty(const LevelComponent* map) const;
    LevelEditSession* session(LevelComponent* map) const;
    bool save(LevelComponent* map);
    bool importAsset(LevelComponent* map, const std::filesystem::path& source, bool overwrite = false);
    bool reimportSource(LevelComponent* map);

private:
    std::unique_ptr<LevelEditState> m_edit;
};
