//
//  LevelFiles.h
//  Cucumber
//

#pragma once

#include "level/LevelDocument.h"

#include <filesystem>
#include <string>

namespace LevelFiles
{
    bool Import(const std::filesystem::path& mapFile, LevelDocument& out, std::string& error);
}
