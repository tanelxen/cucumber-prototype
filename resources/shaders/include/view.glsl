// Данные вида: одинаковы для всех draw call'ов вида и для всех вариантов шейдера.
// Заливаются один раз за вид (RenderDevice::uploadView), binding point 0.
// Раскладка обязана совпадать с UBOViewBlock в UniformBlocks.h.
// Блок объявлен одинаково в вершинном и фрагментном шейдере (того требует линковка),
// неиспользуемые члены ничего не стоят.
layout (std140) uniform ViewBlock {
    mat4 uViewProj;
    vec4 uCameraPos;                // xyz - позиция камеры
    mat4 uLightSpaceMatrices[4];    // [0] - солнце вида, [1..3] - прожекторы (kMaxShadowMatrices)
};
