#include "PoolDay.h"
#include <cstring>

// Pasta com o que foi exportado do 3DS Max (PoolDay.3ds, lightmaps lm_*.tga e texturas)
static const char* PASTA_MAPA = "Scenes/PoolDay/Mapa";
static const char* PASTA_SHADERS = "Scenes/PoolDay/Shaders/";

static GLuint texBranca = 0;   // textura 1x1 usada quando um objeto não tem textura

PoolDay::PoolDay()
{
    // ---------- câmera: no pátio, olhando para a piscina ----------
    pCamera = new CCamera(glm::vec3(6.0f, 1.7f, 3.8f), glm::vec3(0.0f, 1.0f, 0.0f), 200.0f, -10.0f);

    pTimer = new CTimer();
    pTimer->Init();

    pText = new CText();
    pText->InitTextManager();

    bShowGUI = false;
    tempo = 0.0f;

    // mesma direção do sol usada no bake do 3DS Max: [-40,-25,60] (Max) -> (x, z, -y) no OpenGL
    solDir = glm::normalize(glm::vec3(-40.0f, 60.0f, 25.0f));

    // ---------- shaders ----------
    pShader = new CShader();
    std::string s = PASTA_SHADERS;
    pShader->LoadShader("Mapa", (s + "mapa.vert").c_str(), (s + "mapa.frag").c_str());
    pShader->LoadShader("EnvMap", (s + "mapa.vert").c_str(), (s + "envmap.frag").c_str());
    pShader->LoadShader("Skybox", (s + "skybox.vert").c_str(), (s + "skybox.frag").c_str());
    pShader->LoadShader("Particula", (s + "particula.vert").c_str(), (s + "particula.frag").c_str());
    pShader->LoadShader("Text2D", "Scenes/Common/Text2D.vert", "Scenes/Common/Text2D.frag");

    // ---------- texturas extras ----------
    if (!texBranca)
    {
        unsigned char px[4] = { 255, 255, 255, 255 };
        glGenTextures(1, &texBranca);
        glBindTexture(GL_TEXTURE_2D, texBranca);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    std::string pasta = PASTA_MAPA;
    texSujeira = PoolDayMapa::CarregarTextura(pasta + "/sujeira.png");
    texAguaNormal = PoolDayMapa::CarregarTextura(pasta + "/aguan.png");

    // ---------- skybox ----------
    pSkybox = new CSkybox({ "Scenes/PoolDay/Skybox/right.jpg", "Scenes/PoolDay/Skybox/left.jpg",
                            "Scenes/PoolDay/Skybox/top.jpg",   "Scenes/PoolDay/Skybox/bottom.jpg",
                            "Scenes/PoolDay/Skybox/front.jpg", "Scenes/PoolDay/Skybox/back.jpg" });

    // ---------- mapa exportado do 3DS Max ----------
    pMapa = new PoolDayMapa();
    pMapa->Carregar(pasta + "/PoolDay.3ds", pasta);

    // ---------- partículas: vapor da hidromassagem ----------
    pVapor = new PoolDayParticulas();
    pVapor->Iniciar(400);
    PoolDayParte* agua = pMapa->Parte("agua");
    pVapor->areaMin = glm::vec3(9.3f, -0.15f, -3.2f);
    pVapor->areaMax = glm::vec3(11.6f, -0.15f, -0.85f);
    (void)agua;
    for (int i = 0; i < 300; ++i) pVapor->Atualizar(1.0f / 30.0f, pCamera->Position);   // já começa soltando vapor

    // ---------- cubemaps dinâmicos (renderizados uma vez a partir da própria cena) ----------
    cuboPiscina = RenderizaCubemap(glm::vec3(-1.0f, 1.0f, -0.67f), 512);
    posEspelho[0] = glm::vec3(0.0f, 1.4f, -7.8f);    // vestiário vermelho
    posEspelho[1] = glm::vec3(0.0f, 1.4f, 7.8f);     // vestiário azul
    for (int i = 0; i < 2; ++i)
        cuboEspelho[i] = RenderizaCubemap(posEspelho[i] + glm::vec3(1.6f, 0, 0), 512);
}

PoolDay::~PoolDay()
{
    delete pCamera;
    delete pShader;
    delete pTimer;
    delete pText;
    delete pSkybox;
    delete pMapa;
    delete pVapor;
    glDeleteTextures(1, &texSujeira);
    glDeleteTextures(1, &texAguaNormal);
    glDeleteTextures(1, &cuboPiscina);
    glDeleteTextures(2, cuboEspelho);
}

// -------------------------------------------------------------------------------------
// Uniforms de luz e neblina (iguais para os shaders do mapa e de envmap)
// -------------------------------------------------------------------------------------
void PoolDay::ConfiguraLuzes(const glm::vec3& camPos, bool paraCubemap)
{
    pShader->SetVec3("uCamPos", camPos);
    pShader->SetVec3("uSolDir", solDir);
    pShader->SetVec3("uSolCor", solCor);
    pShader->SetVec3("uAmbiente", ambiente);

    int n = (luzesPontuais || paraCubemap) ? (int)(std::min<size_t>)(pMapa->luminarias.size(), 12) : 0;
    pShader->SetInt("uNumLuzes", n);
    for (int i = 0; i < n; ++i)
        pShader->SetVec3("uLuzPos[" + std::to_string(i) + "]", pMapa->luminarias[i]);
    pShader->SetVec3("uLuzCor", luzCor);
    pShader->SetFloat("uLuzAlcance", luzAlcance);

    pShader->SetBool("uSpotLigado", lanterna && !paraCubemap);
    pShader->SetVec3("uSpotPos", pCamera->Position - glm::vec3(0, 0.2f, 0));
    pShader->SetVec3("uSpotDir", pCamera->Front);
    pShader->SetVec3("uSpotCor", glm::vec3(1.0f, 0.95f, 0.85f) * 2.2f);
    pShader->SetFloat("uSpotCosInterno", cos(glm::radians(12.0f)));
    pShader->SetFloat("uSpotCosExterno", cos(glm::radians(20.0f)));

    pShader->SetBool("uFogLigado", fog);
    pShader->SetVec3("uFogCor", fogCor);
    pShader->SetFloat("uFogDensidade", fogDensidade);
}

// -------------------------------------------------------------------------------------
// Objetos opacos do mapa (paredes, pisos, teto, piscina, armários...)
// -------------------------------------------------------------------------------------
void PoolDay::DesenhaMapa(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos, bool paraCubemap)
{
    pShader->Use("Mapa");
    pShader->SetMat4("uView", view);
    pShader->SetMat4("uProj", proj);
    ConfiguraLuzes(camPos, paraCubemap);
    pShader->SetInt("uTexDifusa", 0);
    pShader->SetInt("uTexNormal", 1);
    pShader->SetInt("uTexLightmap", 2);
    pShader->SetInt("uTexSujeira", 3);
    pShader->SetBool("uUsaNormalMap", normalMap);
    pShader->SetBool("uUsaMultitextura", multitextura);
    pShader->SetBool("uUsaLightmap", lightmap);
    pShader->SetFloat("uGanhoLightmap", ganhoLightmap);
    pShader->SetFloat("uAlpha", 1.0f);

    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, texSujeira);
    for (auto& p : pMapa->partes)
    {
        if (p.nome == "agua" || p.nome == "vidro" || p.nome == "espelho") continue;
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, p.texDifusa ? p.texDifusa : texBranca);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, p.texNormal ? p.texNormal : texBranca);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, p.texLightmap ? p.texLightmap : texBranca);
        pShader->SetBool("uTemNormal", p.texNormal != 0);
        pShader->SetBool("uTemLightmap", p.texLightmap != 0);
        pShader->SetVec2("uEscala", p.escala);
        bool lampada = (p.nome == "luminaria");
        pShader->SetVec3("uEmissivo", lampada ? glm::vec3(1.4f, 1.5f, 1.6f) : glm::vec3(0.0f));
        pShader->SetFloat("uBrilho", (p.nome.rfind("par_", 0) == 0 || p.nome.rfind("piso_", 0) == 0 || p.nome == "piscina") ? 0.35f : 0.1f);
        p.Desenhar();
    }
}

// -------------------------------------------------------------------------------------
// Espelhos, água e vidro (environment mapping + blending)
// -------------------------------------------------------------------------------------
void PoolDay::DesenhaReflexivos(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos)
{
    pShader->Use("EnvMap");
    pShader->SetMat4("uView", view);
    pShader->SetMat4("uProj", proj);
    ConfiguraLuzes(camPos, false);
    pShader->SetInt("uCubo", 0);
    pShader->SetInt("uTexNormal", 1);
    pShader->SetInt("uTexDifusa", 2);
    pShader->SetFloat("uTempo", tempo);
    pShader->SetInt("uModo", modoEnv);
    pShader->SetBool("uBlending", blending);
    pShader->SetBool("uUsaNormalMap", normalMap);

    // ---- espelhos (opacos): cubemap do vestiário mais próximo ----
    if (PoolDayParte* esp = pMapa->Parte("espelho"))
    {
        glDisable(GL_BLEND);
        pShader->SetInt("uTipo", 1);
        pShader->SetFloat("uEta", 1.0f / 1.5f);
        int i = glm::distance(camPos, posEspelho[0]) < glm::distance(camPos, posEspelho[1]) ? 0 : 1;
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP, cuboEspelho[i]);
        esp->Desenhar();
    }

    if (blending) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }

    // ---- água ----
    if (PoolDayParte* agua = pMapa->Parte("agua"))
    {
        pShader->SetInt("uTipo", 0);
        pShader->SetFloat("uEta", 1.0f / 1.33f);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP, cuboPiscina);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, texAguaNormal);
        agua->Desenhar();
    }
    // ---- vidro do teto ----
    if (PoolDayParte* vidro = pMapa->Parte("vidro"))
    {
        pShader->SetInt("uTipo", 2);
        pShader->SetFloat("uEta", 1.0f / 1.5f);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP, pSkybox->GetSkyboxTexture());
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, vidro->texDifusa ? vidro->texDifusa : texBranca);
        glDepthMask(GL_FALSE);
        vidro->Desenhar();
        glDepthMask(GL_TRUE);
    }
    glDisable(GL_BLEND);
}

void PoolDay::DesenhaSkybox(const glm::mat4& view, const glm::mat4& proj)
{
    pShader->Use("Skybox");
    pShader->SetMat4("uView", glm::mat4(glm::mat3(view)));
    pShader->SetMat4("uProj", proj);
    pShader->SetInt("uSkybox", 0);
    pShader->SetBool("uFogLigado", fog);
    pShader->SetVec3("uFogCor", fogCor);
    pSkybox->DrawSkybox();
    glDisable(GL_CULL_FACE);   // o mapa é desenhado sem culling (faces de um lado só, vindas do BSP)
}

// -------------------------------------------------------------------------------------
// Cubemap dinâmico: renderiza a cena nas 6 direções a partir de um ponto
// -------------------------------------------------------------------------------------
GLuint PoolDay::RenderizaCubemap(const glm::vec3& centro, int tamanho)
{
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    GLint fboAnterior; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fboAnterior);

    GLuint cubo;
    glGenTextures(1, &cubo);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubo);
    for (int f = 0; f < 6; ++f)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGB8, tamanho, tamanho, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    GLuint fbo, rbo;
    glGenFramebuffers(1, &fbo); glGenRenderbuffers(1, &rbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, tamanho, tamanho);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbo);
    glViewport(0, 0, tamanho, tamanho);

    const glm::vec3 dirs[6] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    const glm::vec3 ups[6]  = { {0,-1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}, {0,-1,0}, {0,-1,0} };
    glm::mat4 proj = glm::perspective(glm::radians(90.0f), 1.0f, 0.05f, 300.0f);
    bool fogAntes = fog; fog = false;
    for (int f = 0; f < 6; ++f)
    {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, cubo, 0);
        glClearColor(0.7f, 0.8f, 0.9f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glm::mat4 view = glm::lookAt(centro, centro + dirs[f], ups[f]);
        glDisable(GL_CULL_FACE);
        DesenhaMapa(view, proj, centro, true);
        DesenhaSkybox(view, proj);
    }
    fog = fogAntes;
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubo);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    glBindFramebuffer(GL_FRAMEBUFFER, fboAnterior);
    glDeleteFramebuffers(1, &fbo); glDeleteRenderbuffers(1, &rbo);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    return cubo;
}

// -------------------------------------------------------------------------------------
void PoolDay::DrawScene(float deltaTime)
{
    pTimer->Update();
    tempo += deltaTime;

    glClearColor(fogCor.r, fogCor.g, fogCor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);

    glm::mat4 projection = glm::perspective(glm::radians(pCamera->Zoom), ASPECT_RATIO, Z_NEAR, Z_FAR);
    glm::mat4 view = pCamera->GetViewMatrix();
    glm::vec3 camPos = pCamera->Position;

    // 1) objetos opacos
    DesenhaMapa(view, projection, camPos, false);
    // 2) céu
    if (skybox) DesenhaSkybox(view, projection);
    // 3) espelhos, água e vidro (transparentes por último)
    DesenhaReflexivos(view, projection, camPos);

    // 4) partículas (vapor)
    if (particulas)
    {
        pVapor->Atualizar(deltaTime, camPos);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        pShader->Use("Particula");
        pShader->SetMat4("uView", view);
        pShader->SetMat4("uProj", projection);
        pShader->SetVec3("uCamDir", glm::vec3(view[0][0], view[1][0], view[2][0]));
        pShader->SetVec3("uCamCima", glm::vec3(view[0][1], view[1][1], view[2][1]));
        pShader->SetVec3("uCamPos", camPos);
        pShader->SetBool("uFogLigado", fog);
        pShader->SetVec3("uFogCor", fogCor);
        pShader->SetFloat("uFogDensidade", fogDensidade);
        pVapor->Desenhar();
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // ---------- texto na tela ----------
    glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glm::mat4 orto = glm::ortho(0.0f, static_cast<float>(SCR_WIDTH), 0.0f, static_cast<float>(SCR_HEIGHT));
    pShader->Use("Text2D");
    pShader->SetMat4("projection", orto);
    pShader->SetVec3("textColor", 1.0f, 1.0f, 1.0f);

    const char* env[] = { "Reflexao", "Refracao", "Fresnel" };
    auto on = [](bool b) { return b ? "ON" : "off"; };
    float y = SCR_HEIGHT - 25.0f;
    pText->RenderText("POOL DAY - Trabalho Final de CG", 10.0f, y, 0.45f); y -= 26.0f;
    pText->RenderText(std::format("[F1] Neblina: {}   [F2] Normal map: {}   [F3] Multitextura: {}   [F4] Sombra estatica (lightmap): {}",
        on(fog), on(normalMap), on(multitextura), on(lightmap)), 10.0f, y, 0.3f); y -= 18.0f;
    pText->RenderText(std::format("[F5] Luzes pontuais: {}   [F6] Lanterna (spot): {}   [F7] Particulas: {}",
        on(luzesPontuais), on(lanterna), on(particulas)), 10.0f, y, 0.3f); y -= 18.0f;
    pText->RenderText(std::format("[F8] Env. map: {}   [F9] Transparencia: {}   [F10] Skybox: {}",
        env[modoEnv], on(blending), on(skybox)), 10.0f, y, 0.3f);
    pText->RenderText(std::format("FPS: {0:.0f}   [ENTER] GUI   [CAPSLOCK] Wireframe   WASD/QE mover", pTimer->GetFPS()), 10.0f, 10.0f, 0.3f);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

// -------------------------------------------------------------------------------------
void PoolDay::Alterna(int tecla)
{
    switch (tecla)
    {
    case GLFW_KEY_F1: fog = !fog; break;
    case GLFW_KEY_F2: normalMap = !normalMap; break;
    case GLFW_KEY_F3: multitextura = !multitextura; break;
    case GLFW_KEY_F4: lightmap = !lightmap; break;
    case GLFW_KEY_F5: luzesPontuais = !luzesPontuais; break;
    case GLFW_KEY_F6: lanterna = !lanterna; break;
    case GLFW_KEY_F7: particulas = !particulas; break;
    case GLFW_KEY_F8: modoEnv = (modoEnv + 1) % 3; break;
    case GLFW_KEY_F9: blending = !blending; break;
    case GLFW_KEY_F10: skybox = !skybox; break;
    }
}

void PoolDay::ProcessSceneInput(GLFWwindow* window, float deltaTime)
{
    InputManager& input = InputManager::GetInstance();

    if (input.IsKeyJustPressed(GLFW_KEY_ENTER))
    {
        bShowGUI = !bShowGUI;
        input.SetCursorMode(bShowGUI ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
        mousePrimeiro = true;   // evita um pulo da câmera ao fechar o painel
    }
    for (int k = GLFW_KEY_F1; k <= GLFW_KEY_F10; ++k)
        if (input.IsKeyJustPressed(k)) Alterna(k);

    if (bShowGUI == false)
    {
        if (input.IsKeyPressed(GLFW_KEY_W)) pCamera->ProcessKeyboard(FORWARD, deltaTime);
        if (input.IsKeyPressed(GLFW_KEY_S)) pCamera->ProcessKeyboard(BACKWARD, deltaTime);
        if (input.IsKeyPressed(GLFW_KEY_A)) pCamera->ProcessKeyboard(LEFT, deltaTime);
        if (input.IsKeyPressed(GLFW_KEY_D)) pCamera->ProcessKeyboard(RIGHT, deltaTime);
        if (input.IsKeyPressed(GLFW_KEY_E)) pCamera->ProcessKeyboard(UP, deltaTime);
        if (input.IsKeyPressed(GLFW_KEY_Q)) pCamera->ProcessKeyboard(DOWN, deltaTime);
        pCamera->MovementSpeed = input.IsKeyPressed(GLFW_KEY_LEFT_SHIFT) ? SPEED_MULTIPLIER : SPEED;

        // Movimento do mouse medido pela posição do cursor (soma tudo o que o mouse andou desde o
        // último quadro). A sensibilidade continua a original da CCamera.
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        if (mousePrimeiro) { mouseX = x; mouseY = y; mousePrimeiro = false; }
        float dx = (float)(x - mouseX), dy = (float)(mouseY - y);
        mouseX = x; mouseY = y;
        if (dx != 0.0f || dy != 0.0f) pCamera->ProcessMouseMovement(dx, dy);
        float sc = input.GetScrollOffset();
        if (sc != 0.0f) pCamera->ProcessMouseScroll(sc);
    }
    else
        ShowGUI();
}

void PoolDay::ShowGUI()
{
    ImGui::Begin("Pool Day - Tecnicas");
    ImGui::Checkbox("F1 Neblina", &fog);
    ImGui::SliderFloat("Densidade", &fogDensidade, 0.0f, 0.06f);
    ImGui::Checkbox("F2 Normal mapping", &normalMap);
    ImGui::Checkbox("F3 Multitextura", &multitextura);
    ImGui::Checkbox("F4 Sombra estatica (lightmap)", &lightmap);
    ImGui::SliderFloat("Ganho do lightmap", &ganhoLightmap, 0.5f, 2.0f);
    ImGui::Checkbox("F5 Luzes pontuais", &luzesPontuais);
    ImGui::Checkbox("F6 Lanterna (spot)", &lanterna);
    ImGui::Checkbox("F7 Particulas (vapor)", &particulas);
    const char* modos[] = { "Reflexao", "Refracao", "Fresnel" };
    ImGui::Combo("F8 Environment map", &modoEnv, modos, 3);
    ImGui::Checkbox("F9 Transparencia (blending)", &blending);
    ImGui::Checkbox("F10 Skybox", &skybox);
    ImGui::ColorEdit3("Cor do sol", (float*)&solCor);
    ImGui::ColorEdit3("Ambiente", (float*)&ambiente);
    ImGui::ColorEdit3("Luminarias", (float*)&luzCor);
    ImGui::End();
}

void PoolDay::SetDebugCamera(glm::vec3 pos, float yaw, float pitch)
{
    pCamera->Position = pos;
    pCamera->Yaw = yaw;
    pCamera->Pitch = pitch;
    pCamera->ProcessMouseMovement(0.0f, 0.0f);   // recalcula os vetores da câmera
}

void PoolDay::SetDebugKeys(const char* teclas)
{
    for (const char* c = teclas; *c; ++c)
        if (*c >= '1' && *c <= '9') Alterna(GLFW_KEY_F1 + (*c - '1'));
        else if (*c == '0') Alterna(GLFW_KEY_F10);
}
