//
//  LevelFiles.cpp
//  Cucumber
//

#include "LevelFiles.h"

#include "core/ProjectManager.h"
#include "assets/MapAsset.h"
#include "assets/MapImporter.h"

#include <iostream>

namespace LevelFiles
{
    bool Import(const std::filesystem::path& mapFile, LevelDocument& out, std::string& error)
    {
        const auto absolutePath = mapFile.is_absolute()
            ? mapFile
            : ProjectManager::Get().assetsPath() / mapFile;

        MapAsset mapData;
        if (!mapData.loadFromFile(absolutePath.string()))
        {
            error = "Cannot open or parse .map file";
            return false;
        }

        LevelDocument imported;
        MapImportReport report;
        std::string importError;
        if (!ImportMapAsset(mapData, imported, report, importError))
        {
            error = "Map import failed: " + importError;
            return false;
        }

        std::cout << "[Import] brushes " << report.brushesImported << "/" << report.brushesRead
                  << ", skipped " << report.brushesSkipped << ", faces dropped " << report.facesDropped
                  << ", entities ignored " << report.entitiesIgnored << std::endl;
        for (const auto& warning : report.warnings) std::cout << "[Import] " << warning << std::endl;

        std::error_code relativeError;
        const auto relativeToAssets = std::filesystem::relative(
            absolutePath, ProjectManager::Get().assetsPath(), relativeError);
        imported.sourceMap = relativeError ? absolutePath.generic_string() : relativeToAssets.generic_string();
        out = std::move(imported);
        return true;
    }
}
