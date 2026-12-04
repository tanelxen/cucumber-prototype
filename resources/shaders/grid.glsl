#shader vertex
#version 410 core

// Один треугольник на весь экран, без буферов: углы берутся из gl_VertexID.
// Глубина вершин 0: сетка рисуется до сцены и без записи глубины.
//
// Два режима:
//   ортографика: плоскость сетки - плоскость вида, координаты берутся по осям uRight / uUp;
//   перспектива: плоскость y = 0, точка находится пересечением луча через пиксель с плоскостью.
//   Оси uRight / uUp при этом (1,0,0) и (0,0,1): так же задаёт плоскость сетки и ортографика.

uniform mat4 uInvViewProj;
uniform mat4 uViewProj;
uniform vec3 uRight;
uniform vec3 uUp;

out vec2 vPlane;    // ортографика: координаты точки в плоскости вида
out vec3 vPlanePoint;
out vec3 vNear;     // перспектива: луч через пиксель (точки на ближней и дальней плоскостях).
out vec3 vFar;      // Обе плоскости проецируются аффинно, поэтому линейная интерполяция по экрану точна.

vec3 unproject(vec2 ndc, float z)
{
    vec4 world = uInvViewProj * vec4(ndc, z, 1.0);
    return world.xyz / world.w;
}

void main()
{
    vec2 ndc = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
    gl_Position = vec4(ndc, 0.0, 1.0);

    vNear = unproject(ndc, -1.0);
    vFar = unproject(ndc, 1.0);

    // В ортографике проекция параллельная: от глубины точка в плоскости вида не зависит
    vec3 onViewPlane = unproject(ndc, 0.0);
    vPlanePoint = onViewPlane;
    vPlane = vec2(dot(onViewPlane, uRight), dot(onViewPlane, uUp));
}

#shader fragment
#version 410 core

in vec2 vPlane;
in vec3 vPlanePoint;
in vec3 vNear;
in vec3 vFar;
out vec4 FragColor;

uniform mat4 uViewProj;
uniform bool uPerspective;
uniform vec3 uCameraPos;
uniform vec3 uCameraForward;
uniform float uPixelSize;       // мировых единиц на физический пиксель (в перспективе при единичной глубине)
uniform vec3 uRight;
uniform vec3 uUp;

uniform float uStep;            // шаг сетки, мировые единицы
uniform float uMajorEvery;      // акцентная линия каждые N клеток
uniform float uPixelScale;      // физических пикселей на логический (retina)
uniform vec3 uAxisColorU;       // цвет линии u = 0 (она идёт вдоль uUp)
uniform vec3 uAxisColorV;       // цвет линии v = 0 (она идёт вдоль uRight)

const float kMinSpacingPx = 8.0;    // логических пикселей: мельче линии прореживаются (шаг x2, x4, ...)
const float kLineWidthPx = 1.0;
const float kAxisWidthPx = 2.0;

const vec3  kGridColor = vec3(0.85);
const float kMinorAlpha = 0.07;
const float kMajorAlpha = 0.18;
const float kAxisAlpha = 0.60;

// Затухание по расстоянию (перспектива). Затухание у горизонта отдельной константы не требует:
// оно считается из реальной плотности линий на экране (см. gridCoverage).
const float kFadeStart = 2048.0;
const float kFadeEnd = 8192.0;
// Затухание по плотности линий: расстояние между соседними линиями на экране (логические px).
// Full - ниже этого значения уровень начинает гаснуть, Gone - при нём погас полностью.
// Полоса затухания на экране тем шире, чем больше отношение Full / Gone (глубина растёт в Full/Gone раз,
// а положение на экране у горизонта ~ 1/глубина). Муар начинается около 2 px, так что Gone не ниже 1.5-2.
const float kMinorFullPx = 6.0;
const float kMinorGonePx = 1.5;
const float kMajorFullPx = 24.0;    // акцентные линии: разреженнее, поэтому начинают гаснуть раньше и мягче
const float kMajorGonePx = 2.0;
const float kAxisFullPx = 48.0;     // оси координат (шаг опорного уровня - uStep * uMajorEvery^2)
const float kAxisGonePx = 2.0;
const float kDepthOffset = 0.000001;  // небольшой сдвиг к камере для предотвращения z-fighting

// Покрытие пикселя линиями сетки с шагом step.
// Возвращает отдельно семейство линий u = const (x) и v = const (y).
// unitsPerPx: |grad u|, |grad v| - сколько мировых единиц плоскости приходится на экранный пиксель по каждой оси.
// Уровень гаснет целиком (оба семейства сразу) по более плотному из двух семейств. Это зависит только от
// экранной плотности линий, то есть от строки экрана, а не от номера конкретной линии: у горизонта всё
// растворяется ровной полосой, без ступенек.
vec2 gridCoverage(vec2 p, vec2 unitsPerPx, float step, float widthPx, float spacingFullPx, float spacingGonePx)
{
    vec2 cells = abs(fract(p / step - 0.5) - 0.5);          // расстояние до ближайшей линии, в клетках
    vec2 spacingPx = step / unitsPerPx;                     // расстояние между линиями на экране
    vec2 distPx = cells * spacingPx;
    vec2 cover = clamp(0.5 * widthPx + 0.5 - distPx, 0.0, 1.0);
    float density = smoothstep(spacingGonePx, spacingFullPx, min(spacingPx.x, spacingPx.y));
    return cover * density;
}

vec4 over(vec4 top, vec4 bottom)
{
    float a = top.a + bottom.a * (1.0 - top.a);
    vec3 rgb = (top.rgb * top.a + bottom.rgb * bottom.a * (1.0 - top.a)) / max(a, 1e-5);
    return vec4(rgb, a);
}

void main()
{
    vec2 plane = vPlane;
    vec3 hit = vPlanePoint;
    bool hitsPlane = true;
    float visibility = 1.0;
    float lodUnitsPerPx = uPixelSize;   // ортографика: размер пикселя постоянный

    // Производные координат плоскости по экранным x и y: d(u,v)/dx и d(u,v)/dy
    vec2 dpdx;
    vec2 dpdy;

    if (uPerspective)   // uniform: ветвление не мешает производным
    {
        vec3 n = vNear;
        vec3 d = vFar - vNear;
        float t = -n.y / d.y;                       // пересечение с плоскостью y = 0
        hit = n + d * t;
        plane = vec2(dot(hit, uRight), dot(hit, uUp));

        hitsPlane = t > 0.0;                        // NaN (луч параллелен плоскости) даёт false
        visibility = 1.0 - smoothstep(kFadeStart, kFadeEnd, length(hit - uCameraPos));

        // Точные производные. vNear и vFar аффинны по экрану, поэтому их dFdx/dFdy постоянны по всему треугольнику
        // (никаких блоков 2x2). Дальше дифференцируем hit = n + d * t аналитически.
        // fwidth(plane) тут не годится: plane ~ 1/sin(угла), у горизонта конечные разности по 2x2 сильно врут.
        vec3 dnx = dFdx(vNear);
        vec3 dny = dFdy(vNear);
        vec3 ddx = dFdx(vFar) - dnx;
        vec3 ddy = dFdy(vFar) - dny;
        float dtx = -(dnx.y + t * ddx.y) / d.y;
        float dty = -(dny.y + t * ddy.y) / d.y;
        vec3 dHx = dnx + ddx * t + d * dtx;
        vec3 dHy = dny + ddy * t + d * dty;
        dpdx = vec2(dot(dHx, uRight), dot(dHx, uUp));
        dpdy = vec2(dot(dHy, uRight), dot(dHy, uUp));

        // Уровень детализации ОДИН на весь экран и зависит от высоты камеры над плоскостью (как в Blender / Godot).
        // Если считать его по пикселям (depth / sin), линии разного ранга (u = 1, 2, 4, ...) обрываются на разных
        // строках экрана: ближние к центру раньше, дальние позже - получается лесенка.
        // Ближайшая видимая точка плоскости лежит на глубине порядка высоты камеры; всё, что дальше и плотнее,
        // растворяет gridCoverage по реальной плотности линий.
        lodUnitsPerPx = uPixelSize * max(abs(uCameraPos.y), 1e-3);
    }
    else
    {
        dpdx = dFdx(plane);                         // в ортографике plane аффинна по экрану: производные точны
        dpdy = dFdy(plane);
    }

    if (!hitsPlane) discard;

    // Длина градиента (L2), а не fwidth (L1): иначе линии под углом к экранным осям выходят толще и размытее
    vec2 unitsPerPx = max(vec2(length(vec2(dpdx.x, dpdy.x)),
                               length(vec2(dpdx.y, dpdy.y))), vec2(1e-6));

    float upp = max(lodUnitsPerPx, 1e-6);
    float minSpacing = kMinSpacingPx * uPixelScale;
    float minorFull = kMinorFullPx * uPixelScale;
    float minorGone = kMinorGonePx * uPixelScale;
    float majorFull = kMajorFullPx * uPixelScale;
    float majorGone = kMajorGonePx * uPixelScale;
    float lineWidth = kLineWidthPx * uPixelScale;

    // Уровень детализации: шаг удваивается, пока клетка мельче minSpacing пикселей.
    // Предыдущий (более частый) уровень плавно гаснет, поэтому переходы между уровнями без скачков.
    float stepPx = uStep / upp;
    float level = max(ceil(log2(minSpacing / stepPx)), 0.0);
    float coarse = uStep * exp2(level);
    float fine = coarse * 0.5;
    float fineFade = level > 0.0
        ? clamp((fine / upp - 0.5 * minSpacing) / (0.5 * minSpacing), 0.0, 1.0)
        : 0.0;

    // Обычные линии. Уровни совпадают на общих линиях, поэтому берём max, а не сумму: яркость не прыгает
    vec2 minorXY = max(gridCoverage(plane, unitsPerPx, coarse, lineWidth, minorFull, minorGone),
                       fineFade * gridCoverage(plane, unitsPerPx, fine, lineWidth, minorFull, minorGone));
    float minor = max(minorXY.x, minorXY.y);

    // Акцентные линии: каждые uMajorEvery клеток, с тем же плавным переходом.
    // Расстояние между ними больше, поэтому у горизонта они гаснут позже обычных
    vec2 majorXY = max(gridCoverage(plane, unitsPerPx, coarse * uMajorEvery, lineWidth, majorFull, majorGone),
                       fineFade * gridCoverage(plane, unitsPerPx, fine * uMajorEvery, lineWidth, majorFull, majorGone));
    float major = max(majorXY.x, majorXY.y);

    vec4 color = vec4(kGridColor, max(minor * kMinorAlpha, major * kMajorAlpha));

    // Оси координат, лежащие в плоскости сетки
    float axisWidth = kAxisWidthPx * uPixelScale;
    float coverU = clamp(0.5 * axisWidth + 0.5 - abs(plane.x) / unitsPerPx.x, 0.0, 1.0);
    float coverV = clamp(0.5 * axisWidth + 0.5 - abs(plane.y) / unitsPerPx.y, 0.0, 1.0);
    // Оси гаснут по плотности опорной сетки с постоянным шагом (без скачков при смене уровня)
    vec2 axisSpacingPx = (uStep * uMajorEvery * uMajorEvery) / unitsPerPx;
    float axisDensity = smoothstep(kAxisGonePx * uPixelScale, kAxisFullPx * uPixelScale,
                                   min(axisSpacingPx.x, axisSpacingPx.y));
    color = over(vec4(uAxisColorV, coverV * kAxisAlpha * axisDensity), color);
    color = over(vec4(uAxisColorU, coverU * kAxisAlpha * axisDensity), color);

    color.a *= visibility;
    if (color.a <= 0.003) discard;

    vec4 gridClip = uViewProj * vec4(hit, 1.0);
    gl_FragDepth = clamp(gridClip.z / gridClip.w * 0.5 + 0.5 - kDepthOffset, 0.0, 1.0);
    FragColor = color;
}
