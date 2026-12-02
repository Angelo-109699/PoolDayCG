#pragma once
// =====================================================================================
//  SISTEMA DE PARTÍCULAS - vapor da hidromassagem
//  Simulação na CPU (Euler), desenho na GPU com instancing (1 quad por partícula).
// =====================================================================================
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>
#include <random>
#include <algorithm>
#include <cmath>

class PoolDayParticulas
{
public:
    struct Particula { glm::vec3 pos, vel; float vida, vidaMax, semente; };

    // área retangular de onde o vapor sai (sobre a água)
    glm::vec3 areaMin{0}, areaMax{0};
    float taxa = 35.0f;                 // partículas por segundo
    std::vector<Particula> ps;

    void Iniciar(size_t maximo)
    {
        maxP = maximo;
        static const float quad[] = { -0.5f,-0.5f, 0.5f,-0.5f, 0.5f,0.5f, -0.5f,-0.5f, 0.5f,0.5f, -0.5f,0.5f };
        glGenVertexArrays(1, &vao); glGenBuffers(1, &vboQuad); glGenBuffers(1, &vboInst);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vboQuad);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
        glBindBuffer(GL_ARRAY_BUFFER, vboInst);
        glBufferData(GL_ARRAY_BUFFER, maxP * 8 * sizeof(float), nullptr, GL_STREAM_DRAW);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(4 * sizeof(float)));
        glVertexAttribDivisor(1, 1); glVertexAttribDivisor(2, 1);
        glBindVertexArray(0);
    }

    void Atualizar(float dt, const glm::vec3& camPos)
    {
        // nascimento
        acumulado += taxa * dt;
        while (acumulado >= 1.0f && ps.size() < maxP)
        {
            acumulado -= 1.0f;
            Particula p;
            p.pos = glm::vec3(Rnd(areaMin.x, areaMax.x), areaMin.y, Rnd(areaMin.z, areaMax.z));
            p.vel = glm::vec3(Rnd(-0.05f, 0.05f), Rnd(0.25f, 0.45f), Rnd(-0.05f, 0.05f));
            p.vidaMax = Rnd(3.0f, 5.5f);
            p.vida = 0.0f;
            p.semente = Rnd(0.0f, 100.0f);
            ps.push_back(p);
        }
        if (acumulado > 1.0f) acumulado = 0.0f;

        // movimento: sobe, desacelera e balança com um "vento" suave
        for (auto& p : ps)
        {
            p.vida += dt;
            p.vel.x += std::sin(p.vida * 1.7f + p.semente) * 0.08f * dt;
            p.vel.z += std::cos(p.vida * 1.3f + p.semente * 1.7f) * 0.08f * dt;
            p.vel.y *= (1.0f - 0.15f * dt);
            p.pos += p.vel * dt;
        }
        // morte
        ps.erase(std::remove_if(ps.begin(), ps.end(), [](const Particula& p) { return p.vida >= p.vidaMax; }), ps.end());
        // blending com alpha: desenhar de trás para frente
        std::sort(ps.begin(), ps.end(), [&](const Particula& a, const Particula& b) {
            return glm::dot(a.pos - camPos, a.pos - camPos) > glm::dot(b.pos - camPos, b.pos - camPos);
        });
    }

    void Desenhar()
    {
        if (ps.empty()) return;
        dados.resize(ps.size() * 8);
        for (size_t i = 0; i < ps.size(); ++i)
        {
            const Particula& p = ps[i];
            float t = p.vida / p.vidaMax;
            float alpha = (std::min)(1.0f, t * 4.0f) * (1.0f - t) * 0.6f;   // aparece e some suave
            float tam = 0.35f + t * 1.4f;                                  // cresce ao subir
            float* d = &dados[i * 8];
            d[0] = p.pos.x; d[1] = p.pos.y; d[2] = p.pos.z; d[3] = tam;
            d[4] = 0.88f; d[5] = 0.92f; d[6] = 0.97f; d[7] = alpha;
        }
        glBindBuffer(GL_ARRAY_BUFFER, vboInst);
        glBufferSubData(GL_ARRAY_BUFFER, 0, dados.size() * sizeof(float), dados.data());
        glBindVertexArray(vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)ps.size());
        glBindVertexArray(0);
    }

    ~PoolDayParticulas()
    {
        if (vao) { glDeleteVertexArrays(1, &vao); glDeleteBuffers(1, &vboQuad); glDeleteBuffers(1, &vboInst); }
    }

private:
    GLuint vao = 0, vboQuad = 0, vboInst = 0;
    size_t maxP = 500;
    float acumulado = 0.0f;
    std::vector<float> dados;
    std::mt19937 rng{ 7 };
    float Rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
};
