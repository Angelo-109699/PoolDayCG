#version 330 core
in vec2 vUV;
in vec4 vCor;
in vec3 vPos;
out vec4 FragColor;
uniform vec3 uCamPos;
uniform bool uFogLigado;
uniform vec3 uFogCor;
uniform float uFogDensidade;
void main()
{
    // particula redonda e suave (sem textura)
    float r = length(vUV - 0.5) * 2.0;
    float a = smoothstep(1.0, 0.0, r);
    a = a * a * vCor.a;
    vec3 c = vCor.rgb;
    if (uFogLigado)
        c = mix(uFogCor, c, clamp(exp(-pow(length(uCamPos - vPos) * uFogDensidade, 2.0)), 0.0, 1.0));
    FragColor = vec4(c, a);
}
