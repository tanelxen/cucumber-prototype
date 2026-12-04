// Тени: аппаратный PCF по 2D-картам (солнце, прожекторы) и радиальным кубическим (точечные).
// Только фрагментный шейдер. Без HAS_SHADOWS файл ничего не объявляет.
// Функции не зависят от глобалов шейдера: всё приходит параметрами (кроме uLightSpaceMatrices из ViewBlock).
//
// Текстуры теней ДОЛЖНЫ иметь GL_TEXTURE_COMPARE_MODE = GL_COMPARE_REF_TO_TEXTURE,
// GL_TEXTURE_COMPARE_FUNC = GL_LEQUAL и фильтр GL_LINEAR (см. ShadowSystem), иначе результат не определён.
// texture() с shadow-сэмплером возвращает долю (0..1) текселей, у которых ref <= сохранённой глубины,
// причём уже билинейно усреднённую по 2x2 текселям.
// #include раскрывается текстуально и до препроцессора GLSL, поэтому стоит ВНЕ #ifdef:
// иначе ViewBlock существовал бы только в теневых вариантах.
#include "view.glsl"

#ifdef HAS_SHADOWS

uniform sampler2DArrayShadow s_shadowMap;
uniform samplerCubeArrayShadow s_pointShadowMap;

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
    float reference = fragmentDepth - bias;
    const float filterRadius = 1.5;                   // каждый тап уже билинейный, поэтому радиус меньше прежних 2.0
    float visibleSamples = 0.0;

    for (int i = 0; i < 4; i++)
    {
        vec2 rotated = vec2(kPoissonDisk[i].x * rotation.x - kPoissonDisk[i].y * rotation.y,
                            kPoissonDisk[i].x * rotation.y + kPoissonDisk[i].y * rotation.x);

        vec3 sampleOffset = (tangent * rotated.x + bitangent * rotated.y) * angularTexelSize * filterRadius;
        vec3 sampleDirection = normalize(lightDirection + sampleOffset);

        visibleSamples += texture(s_pointShadowMap, vec4(sampleDirection, float(slot)), reference);
    }
    return visibleSamples * 0.25;
}

// Направленный свет (солнце): ортографическая проекция, глубина карты линейная.
// 4 билинейных PCF-тапа.
float sunShadowVisibility(vec3 P, vec3 N, float ndotl, int slot)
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
        return 1.0;   // вне усечённого объёма тени - считаем освещённым
    }

    float bias = max(0.0005 * (1.0 - ndotl), 0.00005);
    float reference = projected.z - bias;
    vec2 texelSize = 1.0 / vec2(textureSize(s_shadowMap, 0).xy);

    // 4 билинейных сравнения вместо прежних 9 точечных: каждое усредняет 2x2 текселя,
    // вместе они покрывают примерно те же 3x3 с плавными (а не ступенчатыми) краями.
    const float o = 0.5;
    float visibleSamples = 0.0;
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2(-o, -o) * texelSize, float(slot), reference));
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2( o, -o) * texelSize, float(slot), reference));
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2(-o,  o) * texelSize, float(slot), reference));
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2( o,  o) * texelSize, float(slot), reference));
    return visibleSamples * 0.25;
}

// Прожектор: перспективная проекция, но в карту пишется ЛИНЕЙНАЯ РАДИАЛЬНАЯ глубина (длина / range),
// как у точечных (ShadowSystem::drawCasters с radialDepth = true).
//
// Почему не глубина проекции: она нелинейна (d ~ 1 - near/z), и постоянный bias в её единицах
// соответствует расстоянию в мире, растущему как z^2. При near = 0.1 уже на сотне юнитов он
// измеряется метрами, и предметы ближе этого порога к принимающей поверхности перестают
// отбрасывать тень. В линейной глубине bias можно задать в мировых единицах.
//
// cosOuter - cos внешнего угла конуса (parameters.x), по нему восстанавливается угол обзора карты.
float spotShadowVisibility(vec3 P, vec3 N, float ndotl, int slot,
                           vec3 lightPos, float range, float cosOuter)
{
    const float kNormalOffsetScale = 1.5;   // как у солнца, мировые единицы

    float offsetScale = clamp(1.0 - ndotl, 0.0, 1.0);
    vec3 biasedPos = P + N * offsetScale * kNormalOffsetScale;

    vec4 lightSpacePosition = uLightSpaceMatrices[slot] * vec4(biasedPos, 1.0);
    if (lightSpacePosition.w <= 1e-6) return 1.0;   // за плоскостью проекции света
    vec3 projected = lightSpacePosition.xyz / lightSpacePosition.w * 0.5 + 0.5;

    if (any(lessThan(projected, vec3(0.0))) || any(greaterThan(projected, vec3(1.0))))
    {
        return 1.0;
    }

    float dist = length(biasedPos - lightPos);

    // Bias в мировых единицах из размера текселя карты на этом расстоянии: шаг сетки растёт
    // с расстоянием, поэтому постоянный bias давал бы "угри" вдали и отрыв теней вблизи.
    float tanHalfFov = sqrt(max(1.0 - cosOuter * cosOuter, 0.0)) / max(cosOuter, 1e-3);
    float texelWorld = 2.0 * dist * tanHalfFov / float(textureSize(s_shadowMap, 0).x);
    float tanIncidence = sqrt(max(1.0 - ndotl * ndotl, 0.0)) / max(ndotl, 0.1);
    float biasWorld = texelWorld * (1.0 + min(tanIncidence, 4.0));   // 1..5 текселей, больше на скользящих углах

    float reference = (dist - biasWorld) / max(range, 1e-4);
    vec2 texelSize = 1.0 / vec2(textureSize(s_shadowMap, 0).xy);

    const float o = 0.5;
    float visibleSamples = 0.0;
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2(-o, -o) * texelSize, float(slot), reference));
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2( o, -o) * texelSize, float(slot), reference));
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2(-o,  o) * texelSize, float(slot), reference));
    visibleSamples += texture(s_shadowMap, vec4(projected.xy + vec2( o,  o) * texelSize, float(slot), reference));
    return visibleSamples * 0.25;
}

#endif
