#pragma once
// =====================================================================================
//  PoolDayMapa: carrega o PoolDay.3ds exportado do 3DS Max (via Assimp) mantendo cada
//  objeto separado (paredes, pisos, piscina, água, vidro, espelhos...), com:
//    - textura difusa e normal map (vindos do material do 3DS Max: Diffuse e Bump)
//    - lightmap "lm_<objeto>.tga" (sombra estática assada no 3DS Max)
//  O 3DS Max usa Z para cima; o Assimp converte para Y para cima (OpenGL) ao importar o .3DS.
// =====================================================================================
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>

struct PoolDayParte
{
    std::string nome;
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei numIndices = 0;
    GLuint texDifusa = 0;     // azulejo
    GLuint texNormal = 0;     // normal map (rejunte)
    GLuint texLightmap = 0;   // sombra estática do 3DS Max
    glm::vec2 escala{1.0f};   // tamanho (metros) que a textura cobre no mundo
    glm::vec3 bmin{1e9f}, bmax{-1e9f};

    void Desenhar() const;
};

class PoolDayMapa
{
public:
    std::vector<PoolDayParte> partes;
    std::vector<glm::vec3> luminarias;   // centro de cada luminária fluorescente (luzes pontuais)

    bool Carregar(const std::string& arquivo3ds, const std::string& pasta);
    PoolDayParte* Parte(const std::string& nome);
    ~PoolDayMapa();

    static GLuint CarregarTextura(const std::string& arquivo, bool repetir = true);
};
