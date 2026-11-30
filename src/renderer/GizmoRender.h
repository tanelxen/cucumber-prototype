//
//  DebugRenderer.hpp
//  TryOpenGL
//
//  Created by Fedor Artemenkov on 02.12.24.
//

#pragma once

#include <glm/glm.hpp>
#include <array>
#include <string>
#include <cstdint>
#include <vector>

enum class GizmoIcon : uint8_t { Light, Spot, Sun, Camera, Count };

class GizmoRender
{
public:
    static GizmoRender& Get()
    {
        static GizmoRender instance;
        return instance;
    }
    
    void Initialize();
    void Shutdown();
    void Clear();
    void Flush(const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix, const glm::ivec2& logicalSize);
    
    // Отрисовка геометрии (теперь на массивах)
    void DrawLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color);
    void DrawAABB(const glm::vec3& min, const glm::vec3& max, const glm::vec4& color);
    void DrawSphere(const glm::vec3& center, float radius, const glm::vec4& color, int segments = 16);
    void DrawCircle(const glm::vec3& center, float radius, const glm::vec3& normal, const glm::vec4& color, int segments = 32);
    void DrawCamera(const glm::mat4& modelMatrix, float width, float height, const glm::vec4& color);
    
    // Отрисовка иконок и текста в 3D пространстве (Биллборды)
    void DrawIcon3D(GizmoIcon icon, const glm::vec3& worldPos, const glm::vec4& color = glm::vec4(1.0f), float scale = 1.0f);
    void DrawText3D(const glm::vec3& worldPos, const std::string& text, float scale, const glm::vec4& color);
    
    // Бесконечная сетка: в ортографике в плоскости вида, в перспективе в плоскости y = 0.
    // step в мировых единицах, logicalSize = ViewDesc::size (по нему и GL_VIEWPORT считается масштаб retina).
    void DrawGrid(const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix, bool ortho, float step, const glm::ivec2& logicalSize);
    
public:
    struct IconStyle
    {
        float baseSizePx       = 28.0f;    // логические пиксели на расстоянии referenceDistance
        float referenceDistance = 512.0f;  // мировые единицы
        float falloff          = 0.75f;
        float minSizePx        = 8.0f;
        float maxSizePx        = 64.0f;
        float depthBias        = 8.0f;     // сдвиг к камере при тесте глубины, мировые единицы
        float occludedAlpha    = 0.25f;    // 0 — иконка скрыта за геометрией, 1 — видна всегда
    };
    IconStyle& iconStyle() { return m_IconStyle; }
    
private:
    GizmoRender() = default;
    
    // Константы размера буферов
    static constexpr unsigned int MAX_LINES = 50000;
    static constexpr unsigned int MAX_LINE_VERTICES = MAX_LINES * 2;
    
    static constexpr unsigned int MAX_QUADS = 5000;
    static constexpr unsigned int MAX_TEXT_VERTICES = MAX_QUADS * 6; // 6 вершин на квад (без EBO для простоты батча)
    
    struct LineVertex {
        glm::vec3 position;
        glm::vec4 color;
    };
    
    struct TextureVertex
    {
        glm::vec3 position;
        glm::vec2 uv;
        glm::vec4 color;
    };
    
    // Буфер линий
    unsigned int m_LineVAO = 0, m_LineVBO = 0, m_LineShader = 0;
    std::array<LineVertex, MAX_LINE_VERTICES> m_LineBuffer;
    unsigned int m_LineVertexCount = 0;
    
    // Буфер текста/иконок
    unsigned int m_TexVAO = 0, m_TexVBO = 0, m_TexShader = 0;
    std::array<TextureVertex, MAX_TEXT_VERTICES> m_TexBuffer;
    unsigned int m_TexVertexCount = 0;
    
    unsigned int m_AtlasTexture = 0;
    
    void GenerateAtlas(const std::string& fontPath);
    void CompileShaders();
    
    
    struct GlyphInfo {
        glm::vec2 uvMin;
        glm::vec2 uvMax;
        glm::vec2 size;
        glm::vec2 bearing;
        float advance;
    };
    
    std::array<GlyphInfo, 128> m_Glyphs; // Метрики для ASCII символов
    glm::vec3 m_CamRight{1,0,0};
    glm::vec3 m_CamUp{0,1,0};
    
    glm::vec2 m_IconUVMin;
    glm::vec2 m_IconUVMax;
    
private:
    struct IconInstance { glm::vec3 position; float scale; glm::vec4 color; };
    static_assert(sizeof(IconInstance) == 32, "layout used by icon vertex shader");
    
    static constexpr size_t kIconCount = static_cast<size_t>(GizmoIcon::Count);
    std::array<std::vector<IconInstance>, kIconCount> m_IconInstances;
    std::array<int, kIconCount> m_IconTextures{};   // GL-текстуры принадлежат SpriteRenderer
    unsigned int m_IconVAO = 0, m_IconVBO = 0, m_IconShader = 0;
    size_t m_IconCapacity = 0;
    IconStyle m_IconStyle;
    
    void LoadIcons();
    void DrawIcons(const glm::mat4& view, const glm::mat4& proj, const glm::ivec2& logicalSize);
};
