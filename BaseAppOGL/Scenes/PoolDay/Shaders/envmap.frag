#version 330 core
// =====================================================================================
//  ENVIRONMENT MAPPING (CubeMap) - reflexao, refracao e Fresnel
//   - agua da piscina e da hidromassagem (ondas animadas com normal map)
//   - espelhos dos vestiarios (reflexao)
//   - vidro do teto (reflexao + transparencia)
//  Os cubemaps sao renderizados a partir da propria cena (cubemap dinamico, gerado
//  uma vez no inicio), entao a agua reflete as paredes de verdade, nao so o ceu.
// =====================================================================================
in vec3 vPos;
in vec3 vNormal;
in vec2 vUVLightmap;
out vec4 FragColor;

uniform samplerCube uCubo;        // unidade 0
uniform sampler2D   uTexNormal;   // unidade 1 (ondas)
uniform sampler2D   uTexDifusa;   // unidade 2 (caixilho do vidro)

uniform int   uTipo;              // 0 = agua, 1 = espelho, 2 = vidro
uniform int   uModo;              // F8: 0 = reflexao, 1 = refracao, 2 = fresnel (ambos)
uniform float uTempo;
uniform float uEta;               // ar/agua = 1/1.33
uniform bool  uBlending;          // F9
uniform bool  uUsaNormalMap;      // F2

uniform vec3 uCamPos;
uniform vec3 uSolDir;
uniform vec3 uSolCor;

uniform bool  uFogLigado;
uniform vec3  uFogCor;
uniform float uFogDensidade;

void main()
{
    vec3 N = normalize(cross(dFdx(vPos), dFdy(vPos)));
    if (dot(N, uCamPos - vPos) < 0.0) N = -N;

    if (uTipo == 0 && uUsaNormalMap)
    {
        // duas camadas do normal map rolando em direcoes diferentes = ondas
        vec3 n1 = texture(uTexNormal, vPos.xz * 0.20 + vec2(uTempo * 0.030, uTempo * 0.017)).xyz * 2.0 - 1.0;
        vec3 n2 = texture(uTexNormal, vPos.xz * 0.33 - vec2(uTempo * 0.021, -uTempo * 0.026)).xyz * 2.0 - 1.0;
        vec3 n = n1 + n2;
        N = normalize(vec3(n.x * 0.12, 1.0, n.y * 0.12));   // T = +X, B = +Z, N = +Y
    }

    vec3 V = normalize(uCamPos - vPos);
    vec3 I = -V;

    // ---- REFLEXAO ----
    vec3 R = reflect(I, N);
    vec3 corReflexo = texture(uCubo, R).rgb;

    // ---- REFRACAO (dispersao cromatica: um indice levemente diferente por canal) ----
    vec3 corRefracao;
    corRefracao.r = texture(uCubo, refract(I, N, uEta * 0.997)).r;
    corRefracao.g = texture(uCubo, refract(I, N, uEta)).g;
    corRefracao.b = texture(uCubo, refract(I, N, uEta * 1.003)).b;

    // ---- FRESNEL (Schlick) ----
    float F0 = pow((1.0 - uEta) / (1.0 + uEta), 2.0);
    float F = F0 + (1.0 - F0) * pow(1.0 - max(dot(V, N), 0.0), 5.0);

    vec3 cor;
    float alpha = 1.0;
    if (uTipo == 0)          // AGUA
    {
        vec3 tinta = vec3(0.55, 0.92, 1.0);
        vec3 refr = corRefracao * tinta;
        if (uModo == 0)      cor = corReflexo;
        else if (uModo == 1) cor = refr;
        else                 cor = mix(refr, corReflexo, clamp(F * 1.3 + 0.05, 0.0, 1.0));
        cor += uSolCor * pow(max(dot(R, normalize(uSolDir)), 0.0), 400.0) * 2.0;   // brilho do sol
        alpha = uBlending ? mix(0.45, 0.95, F) : 1.0;
    }
    else if (uTipo == 1)     // ESPELHO
    {
        cor = corReflexo * vec3(0.92, 0.95, 0.97);
    }
    else                     // VIDRO DO TETO
    {
        vec2 uv = vPos.xz / 2.7;
        vec4 caixilho = texture(uTexDifusa, uv);
        cor = mix(corReflexo, caixilho.rgb, caixilho.a);
        alpha = uBlending ? clamp(mix(0.18, 0.7, F) + caixilho.a, 0.0, 1.0) : 1.0;
    }

    if (uFogLigado)
    {
        float dist = length(uCamPos - vPos);
        cor = mix(uFogCor, cor, clamp(exp(-pow(dist * uFogDensidade, 2.0)), 0.0, 1.0));
    }
    FragColor = vec4(cor, alpha);
}
