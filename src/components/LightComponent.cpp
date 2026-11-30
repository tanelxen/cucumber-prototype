//
//  LightComponent.cpp
//  Cucumber
//
//  Created by Fedor Artemenkov on 22.10.26.
//

#include "LightComponent.h"

#include "scene/Entity.h"
#include "renderer/GizmoRender.h"

void LightComponent::save(nlohmann::json& j) const
{
    j["type"] = (int)type;
    j["mode"] = static_cast<int>(mode);
    j["color"] = {color.x, color.y, color.z};
    j["intensity"] = intensity;
    j["range"] = range;
    j["spotAngle"] = spotAngle;
    j["castShadows"] = castShadows;
}

void LightComponent::load(const nlohmann::json& j)
{
    if(j.contains("type")) type = (LightType)j.at("type");
    if (j.contains("mode"))
    {
        const int modeValue = j.at("mode").get<int>();
        if (modeValue >= static_cast<int>(LightMode::Realtime)
            && modeValue <= static_cast<int>(LightMode::BakedAndRealtime))
        {
            mode = static_cast<LightMode>(modeValue);
        }
    }
    if(j.contains("color")) {
        auto c = j.at("color");
        color = glm::vec3(c[0], c[1], c[2]);
    }
    if(j.contains("intensity")) intensity = j.at("intensity");
    if(j.contains("range")) range = j.at("range");
    if(j.contains("spotAngle")) spotAngle = j.at("spotAngle");
    if(j.contains("castShadows")) castShadows = j.at("castShadows");
}

void LightComponent::gizmo()
{
    if (!owner->m_isActive) return;
    
    const GizmoIcon icon = type == LightType::Directional ? GizmoIcon::Sun
    : type == LightType::Spot        ? GizmoIcon::Spot
    : GizmoIcon::Light;
    
    // Оттенок без яркости: тёмный свет не должен давать невидимую иконку
    glm::vec3 tint = color;
    const float peak = std::max({ tint.x, tint.y, tint.z });
    tint = peak > 1e-4f ? tint / peak : glm::vec3(1.0f);
    
    GizmoRender::Get().DrawIcon3D(icon, owner->getTransform().getWorldPosition(), glm::vec4(tint, enabled ? 1.0f : 0.4f));
}
