#version 330 core
// SKYBOX: cubemap do ceu. Perto do horizonte mistura com a neblina.
in vec3 vDir;
out vec4 FragColor;
uniform samplerCube uSkybox;
uniform bool uFogLigado;
uniform vec3 uFogCor;
void main()
{
    vec3 d = normalize(vDir);
    vec3 c = texture(uSkybox, d).rgb;
    if (uFogLigado) c = mix(uFogCor, c, smoothstep(-0.05, 0.25, d.y));
    FragColor = vec4(c, 1.0);
}
