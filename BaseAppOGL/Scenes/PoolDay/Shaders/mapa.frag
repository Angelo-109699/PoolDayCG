#version 330 core
// =====================================================================================
//  Shader do mapa (paredes, pisos, teto, piscina...)
//   - MULTITEXTURA: azulejo + lightmap (sombra do 3DS Max) + mapa de sujeira/umidade
//   - NORMAL MAPPING: rejunte dos azulejos
//   - ILUMINACAO: sol (direcional) + luminarias fluorescentes (pontuais) + lanterna (spot)
//   - SOMBRA ESTATICA: lightmap assado no 3DS Max (Bake to Texture)
//   - NEBLINA (fog exponencial)
// =====================================================================================
in vec3 vPos;
in vec3 vNormal;
in vec2 vUVLightmap;
out vec4 FragColor;

uniform sampler2D uTexDifusa;    // unidade 0
uniform sampler2D uTexNormal;    // unidade 1
uniform sampler2D uTexLightmap;  // unidade 2
uniform sampler2D uTexSujeira;   // unidade 3

uniform vec2  uEscala;           // metros cobertos pela textura (azulejos sempre do tamanho certo)
uniform bool  uTemNormal;
uniform bool  uTemLightmap;
uniform bool  uUsaNormalMap;     // F2
uniform bool  uUsaMultitextura;  // F3
uniform bool  uUsaLightmap;      // F4
uniform float uGanhoLightmap;
uniform vec3  uEmissivo;
uniform float uAlpha;
uniform float uBrilho;           // intensidade do especular

uniform vec3 uCamPos;
uniform vec3 uSolDir;            // direcao PARA o sol
uniform vec3 uSolCor;
uniform vec3 uAmbiente;

#define MAX_LUZES 12
uniform int   uNumLuzes;         // F5 liga/desliga (0 = desligadas)
uniform vec3  uLuzPos[MAX_LUZES];
uniform vec3  uLuzCor;
uniform float uLuzAlcance;

uniform bool  uSpotLigado;       // F6 - lanterna
uniform vec3  uSpotPos;
uniform vec3  uSpotDir;
uniform vec3  uSpotCor;
uniform float uSpotCosInterno;
uniform float uSpotCosExterno;

uniform bool  uFogLigado;        // F1
uniform vec3  uFogCor;
uniform float uFogDensidade;

vec3 Especular(vec3 N, vec3 L, vec3 V, vec3 cor)
{
    vec3 H = normalize(L + V);
    return cor * pow(max(dot(N, H), 0.0), 64.0) * uBrilho;
}

void main()
{
    // ---------- projecao da textura pela posicao no mundo (box mapping) ----------
    // Mesmo mapeamento do UVW Map (Box) aplicado no 3DS Max.
    // normal "chapada" do triangulo (as faces do mapa sao planas) virada para a camera:
    // evita normais suavizadas nos cantos e funciona com faces de um lado so (BSP)
    vec3 Ng = normalize(cross(dFdx(vPos), dFdy(vPos)));
    if (dot(Ng, uCamPos - vPos) < 0.0) Ng = -Ng;
    vec3 a = abs(Ng);
    vec3 T, B;
    if (a.y > a.x && a.y > a.z) { T = vec3(1, 0, 0); B = normalize(cross(Ng, T)); }   // piso / teto
    else                        { B = vec3(0, 1, 0); T = normalize(cross(B, Ng)); }   // parede
    vec2 uv = vec2(dot(vPos, T), dot(vPos, B)) / uEscala;

    // ---------- MULTITEXTURA ----------
    vec4 base = texture(uTexDifusa, uv);
    vec3 albedo = base.rgb;
    if (uUsaMultitextura)
    {
        // 2a textura: sujeira/umidade em escala grande (quebra a repeticao dos azulejos)
        float suj = texture(uTexSujeira, vPos.xz * 0.11 + vPos.y * 0.05).r;
        albedo *= mix(0.78, 1.08, suj);
    }

    // ---------- NORMAL MAPPING ----------
    vec3 N = Ng;
    if (uTemNormal && uUsaNormalMap)
    {
        vec3 nt = texture(uTexNormal, uv).xyz * 2.0 - 1.0;
        nt.xy *= 0.6;                                   // intensidade do relevo
        N = normalize(mat3(T, B, Ng) * nt);
    }

    vec3 V = normalize(uCamPos - vPos);
    vec3 L = normalize(uSolDir);

    // ---------- SOL + SOMBRA ESTATICA (lightmap do 3DS Max = luz direta ja com sombra) ----------
    float sol;
    if (uTemLightmap && uUsaLightmap)
    {
        float lm = texture(uTexLightmap, vUVLightmap).r * uGanhoLightmap;
        // o lightmap guarda N.L da geometria; o normal map acrescenta o detalhe do rejunte
        float nl = max(dot(Ng, L), 0.001);
        sol = lm * clamp(max(dot(N, L), 0.0) / nl, 0.0, 1.5);
    }
    else
        sol = max(dot(N, L), 0.0);   // sem lightmap: luz do sol sem sombra nenhuma

    vec3 luz = uAmbiente + uSolCor * sol;
    vec3 spec = Especular(N, L, V, uSolCor) * clamp(sol * 2.0, 0.0, 1.0);

    // ---------- LUZES PONTUAIS (luminarias fluorescentes) ----------
    for (int i = 0; i < uNumLuzes; ++i)
    {
        vec3 Lv = uLuzPos[i] - vPos;
        float d = length(Lv);
        vec3 Li = Lv / d;
        float at = clamp(1.0 - d / uLuzAlcance, 0.0, 1.0);
        at *= at;
        luz  += uLuzCor * max(dot(N, Li), 0.0) * at;
        spec += Especular(N, Li, V, uLuzCor) * at;
    }

    // ---------- LANTERNA (spot light) ----------
    if (uSpotLigado)
    {
        vec3 Lv = uSpotPos - vPos;
        float d = length(Lv);
        vec3 Ls = Lv / d;
        float teta = dot(-Ls, normalize(uSpotDir));
        float cone = clamp((teta - uSpotCosExterno) / (uSpotCosInterno - uSpotCosExterno), 0.0, 1.0);
        float at = 1.0 / (1.0 + 0.09 * d + 0.032 * d * d);
        luz  += uSpotCor * max(dot(N, Ls), 0.0) * cone * at;
        spec += Especular(N, Ls, V, uSpotCor) * cone * at;
    }

    vec3 cor = albedo * luz + spec + uEmissivo;

    // ---------- NEBLINA ----------
    if (uFogLigado)
    {
        float dist = length(uCamPos - vPos);
        float f = exp(-pow(dist * uFogDensidade, 2.0));
        cor = mix(uFogCor, cor, clamp(f, 0.0, 1.0));
    }

    FragColor = vec4(cor, uAlpha * base.a);
}
