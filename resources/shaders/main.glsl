#shader vertex

#include "include/view.glsl"
#include "include/skinning.glsl"

layout (location = 0) in vec4 position;
layout (location = 1) in vec3 normal;

#ifdef HAS_ALBEDO_MAP
layout (location = 2) in vec2 texCoord;
out vec2 g_TexCoord;
#endif

#ifdef HAS_LIGHT_MAP
layout (location = 5) in vec2 texCoord2;
out vec2 g_TexCoord2;
#endif

out vec3 vFragPos;
out vec3 v_Normal;

uniform mat4 uModel;

// Матрица нормалей без inverse(): cofactor = det * inverse(transpose(m)).
// Умножение на sign(det) сохраняет направление нормали при зеркальных трансформациях.
// В отличие от mat3(uModel) корректна и при неравномерном масштабе.
mat3 normalMatrix(mat3 m)
{
    mat3 cofactor = mat3(cross(m[1], m[2]), cross(m[2], m[0]), cross(m[0], m[1]));
    return cofactor * sign(dot(m[0], cofactor[0]));
}

void main()
{
    vec4 localPosition = position;
    mat3 normalSource = mat3(uModel);

#ifdef HAS_SKINNING
    mat4 skin = skinMatrix();
    localPosition = skin * localPosition;
    normalSource = mat3(uModel * skin);
#endif

    v_Normal = normalize(normalMatrix(normalSource) * normal);
    vFragPos = (uModel * localPosition).xyz;

#ifdef HAS_ALBEDO_MAP
    g_TexCoord = texCoord;
#endif

#ifdef HAS_LIGHT_MAP
    g_TexCoord2 = texCoord2;
#endif

    gl_Position = uViewProj * uModel * localPosition;
}

#shader fragment

#include "include/lights.glsl"
#include "include/shadows.glsl"

#ifdef HAS_ALBEDO_MAP
in vec2 g_TexCoord;
uniform sampler2D s_baseTexture;
#endif

#ifdef HAS_LIGHT_MAP
in vec2 g_TexCoord2;
uniform sampler2D s_lightMap;
#endif

in vec3 vFragPos;
in vec3 v_Normal;

out vec4 FragColor;

// Ambient только для поверхностей без лайтмапы
const vec3 kAmbient = vec3(0.1);

vec3 tonemapReinhard(vec3 c)
{
    return c / (c + vec3(1.0));
}

void main()
{
    vec4 baseColor = vec4(1.0);
#ifdef HAS_ALBEDO_MAP
    baseColor = texture(s_baseTexture, g_TexCoord);
#endif

#ifdef HAS_ALPHA_TEST
    if (baseColor.a < 0.5) discard;
#endif

    // Интерполяция укорачивает нормаль, поэтому нормализуем один раз здесь
    vec3 N = normalize(v_Normal);

#ifdef HAS_LIGHT_MAP
    vec3 lighting = texture(s_lightMap, g_TexCoord2).rgb;
#else
    vec3 lighting = kAmbient;
#endif

#ifdef HAS_SHADOWS
    vec2 noiseRotation = screenNoiseRotation();
#endif

    for (int i = 0; i < uLightCount; i++)
    {
#ifdef HAS_LIGHT_MAP
        // BakedAndRealtime: на лайтмапленных поверхностях такой источник уже запечён
        if (uLights[i].parameters.z > 0.5) continue;
#endif

        vec3 L;
        float attenuation;
        lightVector(i, vFragPos, L, attenuation);

        // Ранний выход до расчёта тени: источники вне радиуса и за спиной поверхности её не считают
        float ndotl = max(dot(N, L), 0.0);
        if (ndotl * attenuation <= 0.0) continue;

        float visibility = 1.0;

#ifdef HAS_SHADOWS
        int slot = int(uLights[i].parameters.y);   // -1 = без тени
        if (slot >= 0)
        {
            int type = lightType(i);
            if (type == LIGHT_POINT)
            {
                visibility = pointShadowVisibility(vFragPos, N, L, ndotl,
                                                   uLights[i].position.xyz, uLights[i].direction.w, slot, noiseRotation);
            }
            else if (type == LIGHT_SPOT)
            {
                visibility = spotShadowVisibility(vFragPos, N, ndotl, slot,
                                                  uLights[i].position.xyz, uLights[i].direction.w, uLights[i].parameters.x);
            }
            else
            {
                visibility = sunShadowVisibility(vFragPos, N, ndotl, slot);
            }
        }
#endif

        lighting += ndotl * lightRadiance(i) * attenuation * visibility;
    }

    FragColor = vec4(tonemapReinhard(baseColor.rgb * lighting), baseColor.a);
}
