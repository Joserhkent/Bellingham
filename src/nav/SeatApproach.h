#pragma once
// Acercamiento a un asiento sin atravesar muebles. Elige un punto de pie libre: el preferido si se llega en línea
// recta (sin "imán"); si no, delante del asiento, entre silla y escritorio, al costado (por donde se entra a una
// carpeta) o detrás, y si el camino recto choca, un punto intermedio para rodear.
// Libre = sin paredes ni columnas (cajas de colisión altas) y sin muebles debajo del cuerpo: rayos hacia abajo
// contra la malla real del edificio deben llegar al piso. Las cajas de los muebles (p. ej. el escritorio docente
// une silla y escritorio en un solo bloque) no sirven para ver el hueco donde uno se para para sentarse.
#include <vector>
#include <glm/glm.hpp>
#include "../core/PlayerCollision.h"

class Entity;

struct SeatSpace
{
    const PlayerCollision* pc{nullptr};
    const Entity* building{nullptr};   // nullptr: solo cajas de colisión (todas)
    float floorY{0.0f};
    float radius{0.20f};               // torso, sin brazos
    bool freeAt(const glm::vec3& p) const;
    bool segmentFree(const glm::vec3& a, const glm::vec3& b, bool startOverlaps) const;
};

struct SeatApproach
{
    bool found{false};
    glm::vec3 stand{0.0f};
    std::vector<glm::vec3> via;
};

SeatApproach planSeatApproach(const SeatSpace& space, const glm::vec3& start, const glm::vec3& preferredStand,
                              const glm::vec3& seatPos, const glm::vec3& facing);
