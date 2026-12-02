#shader vertex

#include "include/skinning.glsl"

layout (location = 0) in vec4 position;

uniform mat4 uModel;
uniform mat4 uVP;
out vec3 vWorldPosition;

void main()
{
    vec4 localPosition = position;

#ifdef HAS_SKINNING
    localPosition = skinMatrix() * localPosition;
#endif

    vec4 worldPosition = uModel * localPosition;
    vWorldPosition = worldPosition.xyz;
    gl_Position = uVP * worldPosition;
}

#shader fragment

in vec3 vWorldPosition;
uniform bool uRadialDepth;
uniform vec3 uLightPosition;
uniform float uFarPlane;

void main()
{
    gl_FragDepth = gl_FragCoord.z;
    if (uRadialDepth)
    {
        gl_FragDepth = length(vWorldPosition - uLightPosition) / uFarPlane;
    }
}
