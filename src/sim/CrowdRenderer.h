#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <vector>

class Model;
class Animator;
class Shader;
struct CrowdAgent;

// Cuerpos humanoides de la multitud (sección 8: "agentes" visibles como personas, no cápsulas).
// Usa assets/avatars/crowd/crowd_<integrante>_<v>.glb: versiones simplificadas (~4.5 k triángulos) de los GLB del
// equipo, con su esqueleto y clips, y ropa/cabello de otro color (tools/crowd/make_crowd_lods.py).
// Para que 180 agentes cuesten poco, los agentes se agrupan por (variante, clip, fase): las matrices de huesos se
// suben una vez por grupo y cada agente solo cambia su matriz de modelo.
class CrowdRenderer
{
public:
    CrowdRenderer();
    ~CrowdRenderer();
    bool load();                       // false si no hay modelos (se dibujan cápsulas)
    bool ready() const { return !m_variants.empty(); }
    void update(float dt);             // avanza los animadores compartidos
    // agents: todos; draw: índices a dibujar. shadow: sin uniformes de material
    void draw(const Shader& shader, const std::vector<CrowdAgent>& agents, const std::vector<int>& draw, float alpha, bool shadow) const;

private:
    static constexpr int kWalkPhases = 3;
    struct Variant
    {
        std::shared_ptr<Model> model;
        std::vector<std::unique_ptr<Animator>> walk;   // kWalkPhases animadores desfasados
        std::unique_ptr<Animator> idle;
    };
    std::vector<Variant> m_variants;
    mutable std::vector<float> m_yaw;       // orientación suavizada por agente
    mutable std::vector<float> m_lastTime;
};
