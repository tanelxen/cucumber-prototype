// Тени: PCF по 2D-картам (солнце, прожекторы) и радиальные кубические (точечные).
// Только фрагментный шейдер. Без HAS_SHADOWS файл ничего не объявляет.
// Функции не зависят от глобалов шейдера: всё приходит параметрами.
#ifdef HAS_SHADOWS

uniform mat4 uLightSpaceMatrices[4];   // [0] - солнце вида, [1..3] - прожекторы
uniform sampler2DArray s_shadowMap;
uniform samplerCubeArray s_pointShadowMap;

// Диск Пуассона для сэмплинга кубической карты
const vec2 kPoissonDisk[4] = vec2[](
    vec2(-0.94201624, -0.39906216),
    vec2( 0.94558609, -0.76890725),
    vec2(-0.094184101, -0.92938870),
    vec2( 0.34495938,  0.29387760)
);

// Случайный поворот диска, одинаковый для всех источников в пикселе: считаем один раз в main.
// Interleaved Gradient Noise.
vec2 screenNoiseRotation()
{
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.0605, 0.00598))));
    float angle = noise * 6.2831853;
    return vec2(cos(angle), sin(angle));
}

// Точечный источник. L - единичный вектор от P к источнику, ndotl = max(dot(N, L), 0).
float pointShadowVisibility(vec3 P, vec3 N, vec3 L, float ndotl,
                            vec3 lightPos, float range, int slot, vec2 rotation)
{
    vec3 lightDirection = -L;   // от источника к фрагменту

    // Сдвиг вдоль нормали (Quake-масштаб); дизеринг скрывает «угри»
    float offsetScale = clamp(1.0 - ndotl, 0.0, 1.0);
    vec3 biasedPos = P + N * offsetScale;
    float fragmentDepth = length(biasedPos - lightPos) / max(range, 0.0001);

    // Локальный базис вокруг луча света
    vec3 helper = abs(lightDirection.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangent = normalize(cross(lightDirection, helper));
    vec3 bitangent = cross(lightDirection, tangent);

    float angularTexelSize = 2.0 / float(textureSize(s_pointShadowMap, 0).x);

    float bias = max(0.002, 0.006 * (1.0 - ndotl));   // bias для радиальной глубины
    const float filterRadius = 2.0;                   // больше - мягче тень, но заметнее шум
    float visibleSamples = 0.0;

    for (int i = 0; i < 4; i++)
    {
        vec2 rotated = vec2(kPoissonDisk[i].x * rotation.x - kPoissonDisk[i].y * rotation.y,
                            kPoissonDisk[i].x * rotation.y + kPoissonDisk[i].y * rotation.x);

        vec3 sampleOffset = (tangent * rotated.x + bitangent * rotated.y) * angularTexelSize * filterRadius;
        vec3 sampleDirection = normalize(lightDirection + sampleOffset);

        float closestDepth = texture(s_pointShadowMap, vec4(sampleDirection, float(slot))).r;
        visibleSamples += (fragmentDepth - bias <= closestDepth) ? 1.0 : 0.0;
    }
    return visibleSamples * 0.25;
}

// Прожектор (isSpot) и направленный свет: 2D-карта, PCF 3x3.
float planarShadowVisibility(vec3 P, vec3 N, float ndotl, int slot, bool isSpot)
{
    // Масштаб смещения для Quake-юнитов. Если тени отрываются от объектов - уменьшите (например, до 1.0)
    const float kNormalOffsetScale = 1.5;

    float offsetScale = clamp(1.0 - ndotl, 0.0, 1.0);
    // Смещаем мировую позицию ДО умножения на матрицу LightSpace
    vec3 biasedPos = P + N * offsetScale * kNormalOffsetScale;

    vec4 lightSpacePosition = uLightSpaceMatrices[slot] * vec4(biasedPos, 1.0);
    vec3 projected = lightSpacePosition.xyz / lightSpacePosition.w * 0.5 + 0.5;

    if (any(lessThan(projected, vec3(0.0))) || any(greaterThan(projected, vec3(1.0))))
    {
        return 1.0;   // вне усечённого конуса тени - считаем освещённым
    }

    // Нелинейная глубина проекции и для прожектора, и для направленного света
    float bias = isSpot ? max(0.001  * (1.0 - ndotl), 0.0001)
                        : max(0.0005 * (1.0 - ndotl), 0.00005);

    vec2 texelSize = 1.0 / vec2(textureSize(s_shadowMap, 0).xy);
    float visibleSamples = 0.0;

    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float closestDepth = texture(s_shadowMap,
                vec3(projected.xy + vec2(x, y) * texelSize, float(slot))).r;
            visibleSamples += (projected.z - bias <= closestDepth) ? 1.0 : 0.0;
        }
    }
    return visibleSamples / 9.0;
}

#endif
