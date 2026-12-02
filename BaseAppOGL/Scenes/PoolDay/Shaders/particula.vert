#version 330 core
// SISTEMA DE PARTICULAS: um quadrado por particula (instancing), sempre virado para a camera
layout (location = 0) in vec2 aCanto;       // -0.5..0.5
layout (location = 1) in vec4 aPosTam;      // por instancia: posicao + tamanho
layout (location = 2) in vec4 aCor;         // por instancia: cor + alpha
uniform mat4 uView;
uniform mat4 uProj;
uniform vec3 uCamDir;   // direita da camera
uniform vec3 uCamCima;  // cima da camera
out vec2 vUV;
out vec4 vCor;
out vec3 vPos;
void main()
{
    vec3 p = aPosTam.xyz + (uCamDir * aCanto.x + uCamCima * aCanto.y) * aPosTam.w;
    vUV = aCanto + 0.5;
    vCor = aCor;
    vPos = p;
    gl_Position = uProj * uView * vec4(p, 1.0);
}
