#include "PoolDayMapa.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <Engine/stb_image.h>
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <cstddef>

struct VerticeMapa
{
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;      // canal 1 do 3DS Max (Unwrap UVW) = coordenada do lightmap
};

// O importador de .3DS do Assimp já coloca no nó raiz a rotação de Z para cima (3DS Max)
// para Y para cima (OpenGL): (x, y, z) do Max vira (x, z, -y). Basta aplicar as matrizes dos nós.
static glm::vec3 ParaGLM(const aiVector3D& v) { return glm::vec3(v.x, v.y, v.z); }

static std::string Minusculo(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

static bool Existe(const std::string& f) { std::ifstream t(f); return t.good(); }

GLuint PoolDayMapa::CarregarTextura(const std::string& arquivo, bool repetir)
{
    stbi_set_flip_vertically_on_load(true);
    int w, h, c;
    unsigned char* dados = stbi_load(arquivo.c_str(), &w, &h, &c, 0);
    if (!dados)
    {
        std::cerr << "[PoolDay] Textura nao encontrada: " << arquivo << std::endl;
        return 0;
    }
    GLenum fmt = c == 1 ? GL_RED : c == 3 ? GL_RGB : GL_RGBA;
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, dados);
    glGenerateMipmap(GL_TEXTURE_2D);
    GLint wrap = repetir ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (glewIsSupported("GL_EXT_texture_filter_anisotropic"))
    {
        GLfloat maxAniso = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, (std::min)(maxAniso, 8.0f));
    }
    stbi_image_free(dados);
    return t;
}

void PoolDayParte::Desenhar() const
{
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, numIndices, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

PoolDayParte* PoolDayMapa::Parte(const std::string& nome)
{
    for (auto& p : partes)
        if (p.nome == nome) return &p;
    return nullptr;
}

// Tamanho (em metros) que cada textura cobre: casa com a escala dos azulejos
static glm::vec2 EscalaPara(const std::string& nome)
{
    if (nome.rfind("par_", 0) == 0) return glm::vec2(1.35f, 3.375f);   // parede: 4 x 10 azulejos
    if (nome.rfind("piso_", 0) == 0) return glm::vec2(1.35f);
    if (nome == "piscina" || nome == "agua") return glm::vec2(1.35f);
    if (nome == "teto") return glm::vec2(3.0f);
    if (nome == "vidro") return glm::vec2(2.7f);
    if (nome == "divisoria") return glm::vec2(2.0f);
    return glm::vec2(1.0f);
}

bool PoolDayMapa::Carregar(const std::string& arquivo3ds, const std::string& pasta)
{
    Assimp::Importer imp;
    const aiScene* cena = imp.ReadFile(arquivo3ds, aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices);
    if (!cena || !cena->mRootNode)
    {
        std::cerr << "[PoolDay] Erro ao abrir " << arquivo3ds << ": " << imp.GetErrorString() << std::endl;
        return false;
    }

    // percorre os nós acumulando as transformações
    struct Item { const aiNode* no; aiMatrix4x4 m; };
    std::vector<Item> pilha = { { cena->mRootNode, aiMatrix4x4() } };
    std::vector<glm::vec3> pontosLuminaria;

    while (!pilha.empty())
    {
        Item it = pilha.back(); pilha.pop_back();
        aiMatrix4x4 mat = it.m * it.no->mTransformation;
        aiMatrix3x3 matN = aiMatrix3x3(mat); matN.Inverse(); matN.Transpose();
        for (unsigned c = 0; c < it.no->mNumChildren; ++c) pilha.push_back({ it.no->mChildren[c], mat });

        for (unsigned k = 0; k < it.no->mNumMeshes; ++k)
        {
            const aiMesh* m = cena->mMeshes[it.no->mMeshes[k]];
            PoolDayParte p;
            p.nome = Minusculo(it.no->mName.C_Str());

            std::vector<VerticeMapa> vs(m->mNumVertices);
            for (unsigned i = 0; i < m->mNumVertices; ++i)
            {
                vs[i].pos = ParaGLM(mat * m->mVertices[i]);
                aiVector3D n = m->HasNormals() ? (matN * m->mNormals[i]) : aiVector3D(0, 0, 1);
                vs[i].normal = glm::normalize(ParaGLM(n));
                vs[i].uv = m->HasTextureCoords(0) ? glm::vec2(m->mTextureCoords[0][i].x, m->mTextureCoords[0][i].y) : glm::vec2(0);
                p.bmin = glm::min(p.bmin, vs[i].pos); p.bmax = glm::max(p.bmax, vs[i].pos);
                if (p.nome == "luminaria") pontosLuminaria.push_back(vs[i].pos);
            }
            std::vector<unsigned> idx;
            for (unsigned f = 0; f < m->mNumFaces; ++f)
                for (unsigned j = 0; j < m->mFaces[f].mNumIndices; ++j) idx.push_back(m->mFaces[f].mIndices[j]);

            glGenVertexArrays(1, &p.vao); glGenBuffers(1, &p.vbo); glGenBuffers(1, &p.ebo);
            glBindVertexArray(p.vao);
            glBindBuffer(GL_ARRAY_BUFFER, p.vbo);
            glBufferData(GL_ARRAY_BUFFER, vs.size() * sizeof(VerticeMapa), vs.data(), GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ebo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned), idx.data(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VerticeMapa), (void*)offsetof(VerticeMapa, pos));
            glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(VerticeMapa), (void*)offsetof(VerticeMapa, normal));
            glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(VerticeMapa), (void*)offsetof(VerticeMapa, uv));
            glBindVertexArray(0);
            p.numIndices = (GLsizei)idx.size();

            // ---- texturas do material (nomes 8.3 do .3DS) ----
            const aiMaterial* mat3ds = cena->mMaterials[m->mMaterialIndex];
            aiString t;
            if (mat3ds->GetTexture(aiTextureType_DIFFUSE, 0, &t) == AI_SUCCESS)
                p.texDifusa = CarregarTextura(pasta + "/" + Minusculo(t.C_Str()));
            if (mat3ds->GetTexture(aiTextureType_NORMALS, 0, &t) == AI_SUCCESS || mat3ds->GetTexture(aiTextureType_HEIGHT, 0, &t) == AI_SUCCESS)
                p.texNormal = CarregarTextura(pasta + "/" + Minusculo(t.C_Str()));
            std::string lm = pasta + "/lm_" + p.nome + ".tga";
            if (Existe(lm)) p.texLightmap = CarregarTextura(lm, false);
            p.escala = EscalaPara(p.nome);

            std::cout << "[PoolDay] " << p.nome << ": " << vs.size() << " vertices"
                      << (p.texNormal ? " +normal" : "") << (p.texLightmap ? " +lightmap" : "") << std::endl;
            partes.push_back(p);
        }
    }

    // ---- agrupa os vértices das luminárias em lâmpadas (cada uma vira uma luz pontual) ----
    std::vector<std::vector<glm::vec3>> grupos;
    for (auto& v : pontosLuminaria)
    {
        bool achou = false;
        for (auto& g : grupos)
            if (glm::distance(glm::vec2(g[0].x, g[0].z), glm::vec2(v.x, v.z)) < 2.5f) { g.push_back(v); achou = true; break; }
        if (!achou) grupos.push_back({ v });
    }
    for (auto& g : grupos)
    {
        glm::vec3 c(0); for (auto& v : g) c += v; c /= (float)g.size();
        luminarias.push_back(c - glm::vec3(0, 0.25f, 0));
    }
    std::cout << "[PoolDay] " << partes.size() << " objetos, " << luminarias.size() << " luminarias" << std::endl;
    return !partes.empty();
}

PoolDayMapa::~PoolDayMapa()
{
    for (auto& p : partes)
    {
        glDeleteVertexArrays(1, &p.vao); glDeleteBuffers(1, &p.vbo); glDeleteBuffers(1, &p.ebo);
        GLuint ts[3] = { p.texDifusa, p.texNormal, p.texLightmap };
        glDeleteTextures(3, ts);
    }
}
