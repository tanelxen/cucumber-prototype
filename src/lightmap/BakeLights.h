//
//  BakeLights.h
//  Cucumber
//

#pragma once

#include "LightmapBaker.h"

#include <vector>

class WorldScene;

// Активные включённые лампы с режимом Baked или BakedAndRealtime
std::vector<LightmapBakeLight> CollectBakeLights(const WorldScene& scene);
