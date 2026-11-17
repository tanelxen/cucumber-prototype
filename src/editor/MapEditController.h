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

struct MapComponent;
class LevelEditSession;
class LevelEditState;

class MapEditController
{
public:
    MapEditController();
    ~MapEditController();

    MapEditController(const MapEditController&) = delete;
    MapEditController& operator=(const MapEditController&) = delete;

    bool begin(MapComponent* map);
    void end(MapComponent* map = nullptr);
    bool isEditing(const MapComponent* map) const;
    bool isDirty(const MapComponent* map) const;
    LevelEditSession* session(MapComponent* map) const;
    bool save(MapComponent* map);
    bool importAsset(MapComponent* map, const std::filesystem::path& source, bool overwrite = false);
    bool reimportSource(MapComponent* map);

private:
    std::unique_ptr<LevelEditState> m_edit;
};
