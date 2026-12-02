#version 330 core
// Vertices do mapa: posicao, normal e UV do lightmap (canal 1 do Unwrap UVW no 3DS Max)
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUVLightmap;

uniform mat4 uView;
uniform mat4 uProj;

out vec3 vPos;
out vec3 vNormal;
out vec2 vUVLightmap;

void main()
{
    vPos = aPos;                 // o mapa ja esta em coordenadas de mundo
    vNormal = aNormal;
    vUVLightmap = aUVLightmap;
    gl_Position = uProj * uView * vec4(aPos, 1.0);
}
