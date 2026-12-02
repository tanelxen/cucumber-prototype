// Источники света: UBO и геометрия освещения (направление, затухание). Только фрагментный шейдер.
// Тени живут в shadows.glsl и от этого файла не зависят.

const int LIGHT_DIRECTIONAL = 0;
const int LIGHT_POINT       = 1;
const int LIGHT_SPOT        = 2;

struct LightData {
    vec4 position;   // xyz - позиция, w - тип (LIGHT_*)
    vec4 direction;  // xyz - НОРМАЛИЗОВАННОЕ направление, w - радиус (в Quake-юнитах)
    vec4 color;      // xyz - цвет, w - интенсивность
    vec4 parameters; // x - cos внешнего угла прожектора
                     // y - слот тени (-1 = без тени)
                     // z - 1 для BakedAndRealtime (на лайтмапленных поверхностях уже запечён)
                     // w - cos внутреннего угла прожектора (считается на CPU)
};

// Имя и binding (1) используются в ShaderVariant::init и RenderDevice::init
layout (std140) uniform LightingBlock {
    LightData uLights[16];
    int uLightCount;
};

int lightType(int i)
{
    return int(uLights[i].position.w);
}

vec3 lightRadiance(int i)
{
    return uLights[i].color.rgb * uLights[i].color.w;
}

// L — единичный вектор от точки P к источнику, attenuation — затухание (0 = свет не достаёт)
void lightVector(int i, vec3 P, out vec3 L, out float attenuation)
{
    if (lightType(i) == LIGHT_DIRECTIONAL)
    {
        L = -uLights[i].direction.xyz;
        attenuation = 1.0;
        return;
    }

    vec3 toLight = uLights[i].position.xyz - P;
    float dist = length(toLight);
    L = toLight / max(dist, 1e-4);

    // Гладкое затухание 4-й степени: на границе радиуса интенсивность (и ступенчатость PCF) строго 0
    float range = max(uLights[i].direction.w, 0.0001);
    float ratio = clamp(dist / range, 0.0, 1.0);
    float ratio2 = ratio * ratio;
    attenuation = clamp(1.0 - ratio2 * ratio2, 0.0, 1.0);
    attenuation *= attenuation;   // квадратичный спад для естественной мягкости лампы

    if (lightType(i) == LIGHT_SPOT)
    {
        float coneCosine = dot(-L, uLights[i].direction.xyz);
        attenuation *= smoothstep(uLights[i].parameters.x, uLights[i].parameters.w, coneCosine);
    }
}
