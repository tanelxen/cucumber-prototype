//
//  UniformBlocks.h
//  Cucumber
//
//  C++-зеркала uniform-блоков шейдеров и их binding point'ы.
//  Раскладка обязана совпадать с resources/shaders/include/view.glsl (std140).
//

#pragma once

#include <glm/glm.hpp>

namespace UniformBinding
{
    constexpr unsigned int View     = 0;   // ViewBlock     (include/view.glsl)
    constexpr unsigned int Lighting = 1;   // LightingBlock (include/lights.glsl)
}

// Сколько матриц теней лежит в ViewBlock: [0] - солнце вида, [1..] - прожекторы.
// Должно совпадать с размером uLightSpaceMatrices в view.glsl.
constexpr int kMaxShadowMatrices = 4;

struct UBOViewBlock
{
    glm::mat4 viewProj;
    glm::vec4 cameraPos;                               // xyz - позиция, w не используется
    glm::mat4 lightSpace[kMaxShadowMatrices];
};

static_assert(sizeof(UBOViewBlock) == 64 + 16 + 64 * kMaxShadowMatrices,
              "UBOViewBlock must match std140 layout of ViewBlock");
