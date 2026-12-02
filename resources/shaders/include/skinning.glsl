// Скиннинг: общий для generic.glsl и shadow.glsl (позже и для pick.glsl). Только вершинный шейдер.
// Атрибуты 3 и 4 должны совпадать с раскладкой VAO скиннинговых мешей.
#ifdef HAS_SKINNING
layout (location = 3) in ivec4 boneIndices;
layout (location = 4) in vec4 boneWeights;

uniform mat4 uBones[128];

mat4 skinMatrix()
{
    return uBones[boneIndices[0]] * boneWeights[0]
         + uBones[boneIndices[1]] * boneWeights[1]
         + uBones[boneIndices[2]] * boneWeights[2]
         + uBones[boneIndices[3]] * boneWeights[3];
}
#endif
