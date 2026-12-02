#pragma once
#include "Engine/CSceneBase.h"
#include "Engine/CCamera.h"
#include "Engine/CShader.h"
#include "Engine/CTextures.h"
#include "Engine/CTimer.h"
#include "Engine/CText.h"
#include "Engine/CSkybox.h"
#include "Scenes/PoolDay/PoolDayMapa.h"
#include "Scenes/PoolDay/PoolDayParticulas.h"

// =====================================================================================
//  Cena PoolDay - Trabalho Final de Computação Gráfica
//  Recriação do mapa fy_pool_day (Counter-Strike 2) com as técnicas da disciplina.
//  Teclas F1..F10 ligam/desligam cada técnica (os números 0-9 trocam de cena na BaseApp).
// =====================================================================================
class PoolDay : public CSceneBase
{
public:
    PoolDay();
    ~PoolDay();

    virtual void DrawScene(float deltaTime);
    virtual void ProcessSceneInput(GLFWwindow* window, float deltaTime);

    void ShowGUI();

    // usados apenas para gerar capturas de tela automáticas (testes)
    void SetDebugCamera(glm::vec3 pos, float yaw, float pitch);
    void SetDebugKeys(const char* teclas);

private:
    void DesenhaMapa(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos, bool paraCubemap);
    void DesenhaReflexivos(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos);
    void DesenhaSkybox(const glm::mat4& view, const glm::mat4& proj);
    void ConfiguraLuzes(const glm::vec3& camPos, bool paraCubemap);
    GLuint RenderizaCubemap(const glm::vec3& centro, int tamanho);
    void Alterna(int tecla);

    CCamera* pCamera;
    CShader* pShader;
    CTimer* pTimer;
    CText* pText;
    CSkybox* pSkybox;
    PoolDayMapa* pMapa;
    PoolDayParticulas* pVapor;

    GLuint texSujeira;
    GLuint texAguaNormal;
    GLuint cuboPiscina;          // cubemap dinâmico (reflexo da água)
    GLuint cuboEspelho[2];       // cubemaps dos espelhos (vestiário vermelho e azul)
    glm::vec3 posEspelho[2];

    bool bShowGUI;
    float tempo;

    // ---------- estado das técnicas (F1..F10) ----------
    bool fog = true;            // F1
    bool normalMap = true;      // F2
    bool multitextura = true;   // F3
    bool lightmap = true;       // F4
    bool luzesPontuais = true;  // F5
    bool lanterna = false;      // F6
    bool particulas = true;     // F7
    int  modoEnv = 2;           // F8: 0 reflexão, 1 refração, 2 fresnel
    bool blending = true;       // F9
    bool skybox = true;         // F10

    // ---------- parâmetros de luz / neblina (ajustáveis na GUI) ----------
    glm::vec3 solDir;
    glm::vec3 solCor = glm::vec3(1.0f, 0.96f, 0.88f) * 1.05f;
    glm::vec3 ambiente = glm::vec3(0.36f, 0.39f, 0.45f);
    glm::vec3 luzCor = glm::vec3(0.75f, 0.82f, 0.95f);
    float luzAlcance = 7.5f;
    glm::vec3 fogCor = glm::vec3(0.78f, 0.86f, 0.93f);
    float fogDensidade = 0.018f;
    // posição do cursor no quadro anterior (o InputManager guarda só o último evento do mouse,
    // então em FPS baixo parte do movimento se perdia; aqui o movimento é medido pela posição)
    double mouseX = 0.0, mouseY = 0.0;
    bool mousePrimeiro = true;
    float ganhoLightmap = 1.75f;   // o bake do Arnold grava N.L * 0,57: compensa para voltar a N.L
};
