#include "SeatApproach.h"
#include "../core/Entity.h"
#include "../core/Ray.h"
#include <utility>
#include <queue>
#include <algorithm>
#include <cmath>

bool SeatSpace::freeAt(const glm::vec3& p) const
{
    const glm::vec3 bMin(p.x - radius, floorY + 0.28f, p.z - radius), bMax(p.x + radius, floorY + 1.67f, p.z + radius);
    if (pc)
        for (const auto& c : pc->wallColliders)
        {
            // Con la malla disponible, lo bajo (mesas, sillas, bancas, tarimas: tope < 1.3 m) se mira con rayos
            if (building && c.maxPoint.y < floorY + 1.30f) continue;
            if (c.intersects(bMin, bMax)) return false;
        }
    if (!building) return true;
    const glm::vec2 offs[] = { { 0.0f, 0.0f }, { 0.9f, 0.0f }, { -0.9f, 0.0f }, { 0.0f, 0.9f }, { 0.0f, -0.9f },
                               { 0.64f, 0.64f }, { -0.64f, 0.64f }, { 0.64f, -0.64f }, { -0.64f, -0.64f } };
    for (const auto& o : offs)
    {
        const Ray ray(glm::vec3(p.x + o.x * radius, floorY + 1.20f, p.z + o.y * radius), glm::vec3(0.0f, -1.0f, 0.0f));
        float t = 0.0f;
        glm::vec3 hit(0.0f);
        if (building->intersectRay(ray, t, hit, true) && t < 1.5f && hit.y > floorY + 0.26f) return false;   // mueble debajo (una tarima o un peldaño de 20 cm sí se pisa)
    }
    return true;
}

bool SeatSpace::segmentFree(const glm::vec3& a, const glm::vec3& b, bool startOverlaps) const
{
    const float L = glm::distance(glm::vec2(a.x, a.z), glm::vec2(b.x, b.z));
    for (float d = 0.0f; d <= L + 1e-4f; d += 0.02f)
    {
        if (d < (startOverlaps ? 0.30f : 0.08f)) continue;   // tolera el solape de donde ya está parado
        if (!freeAt(glm::mix(a, b, L > 1e-4f ? std::min(1.0f, d / L) : 1.0f))) return false;
    }
    return true;
}

SeatApproach planSeatApproach(const SeatSpace& space, const glm::vec3& start, const glm::vec3& preferred,
                              const glm::vec3& seatPos, const glm::vec3& facing)
{
    SeatApproach out;
    const bool startOverlaps = !space.freeAt(start);
    if (space.freeAt(preferred) && space.segmentFree(start, preferred, startOverlaps))
    {
        out.found = true;
        out.stand = preferred;
        return out;
    }
    const glm::vec3 fwd = glm::normalize(glm::vec3(facing.x, 0.0f, facing.z));
    const glm::vec3 right(-fwd.z, 0.0f, fwd.x);
    const glm::vec3 base(seatPos.x, preferred.y, seatPos.z);
    std::vector<std::pair<glm::vec3, float>> stands;   // candidato y penalización (se prefiere el frente)
    for (float df : { 0.40f, 0.34f, 0.30f, 0.50f }) stands.push_back({ base + fwd * df, 0.0f });
    for (float side : { 1.0f, -1.0f })
        for (float dl : { 0.55f, 0.65f, 0.80f, 0.95f })
            for (float df : { 0.10f, 0.0f, 0.25f, -0.15f })
                stands.push_back({ base + right * (side * dl) + fwd * df, 0.15f + 0.3f * dl });
    // Nada detrás del respaldo: desde ahí bajar al asiento es atravesar la silla

    // Desde el punto de pie el cuerpo se desliza al asiento al sentarse: ese tramo (salvo los últimos 30 cm, que
    // son el propio asiento) debe estar libre para las piernas, o se atravesaría el respaldo o el escritorio
    // Se miran rayos de piernas (radio 0.14 m); la superficie del propio asiento no cuenta, sí respaldo y paleta
    const float seatY = seatPos.y;
    auto legsFreeAt = [&](const glm::vec3& p) {
        if (!space.building) return true;
        const glm::vec2 offs[] = { { 0.0f, 0.0f }, { 0.14f, 0.0f }, { -0.14f, 0.0f }, { 0.0f, 0.14f }, { 0.0f, -0.14f } };
        for (const auto& o : offs)
        {
            const Ray ray(glm::vec3(p.x + o.x, space.floorY + 1.20f, p.z + o.y), glm::vec3(0.0f, -1.0f, 0.0f));
            float t = 0.0f;
            glm::vec3 hit(0.0f);
            if (space.building->intersectRay(ray, t, hit, true) && t < 1.5f && hit.y > space.floorY + 0.26f &&
                std::abs(hit.y - seatY) > 0.07f)
                return false;
        }
        return true;
    };
    auto slideFree = [&](const glm::vec3& c) {
        const float L = glm::distance(glm::vec2(c.x, c.z), glm::vec2(base.x, base.z));
        for (float d = 0.0f; d < L - 0.12f; d += 0.02f)
            if (!legsFreeAt(glm::mix(c, base, d / L))) return false;
        return true;
    };

    // Rejilla local de 10 cm alrededor del integrante y del asiento; Dijkstra (8 vecinos) con celdas evaluadas
    // a demanda, como un A* de navegación a escala de mueble (el grafo del edificio es demasiado grueso aquí)
    const float cell = 0.10f;
    const glm::vec2 lo = glm::min(glm::vec2(start.x, start.z), glm::vec2(base.x, base.z)) - glm::vec2(1.4f);
    const glm::vec2 hi = glm::max(glm::vec2(start.x, start.z), glm::vec2(base.x, base.z)) + glm::vec2(1.4f);
    const int nx = int(std::ceil((hi.x - lo.x) / cell)) + 1, nz = int(std::ceil((hi.y - lo.y) / cell)) + 1;
    auto worldOf = [&](int ix, int iz) { return glm::vec3(lo.x + ix * cell, preferred.y, lo.y + iz * cell); };
    auto cellOf = [&](const glm::vec3& p) { return glm::ivec2(int(std::round((p.x - lo.x) / cell)), int(std::round((p.z - lo.y) / cell))); };
    std::vector<signed char> freeCache(size_t(nx) * nz, -1);
    auto freeCell = [&](int ix, int iz) {
        signed char& f = freeCache[size_t(iz) * nx + ix];
        if (f < 0) f = space.freeAt(worldOf(ix, iz)) ? 1 : 0;
        return f == 1;
    };
    std::vector<float> g(size_t(nx) * nz, 1e9f);
    std::vector<int> parent(size_t(nx) * nz, -1);
    const glm::ivec2 sc = cellOf(start);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    const int s0 = sc.y * nx + sc.x;
    g[s0] = 0.0f;
    open.push({ 0.0f, s0 });
    while (!open.empty())
    {
        const auto [d, id] = open.top();
        open.pop();
        if (d > g[id] || d > 6.0f) continue;
        const int ix = id % nx, iz = id / nx;
        const bool inStartBlob = startOverlaps && glm::distance(glm::vec2(worldOf(ix, iz).x, worldOf(ix, iz).z), glm::vec2(start.x, start.z)) < 0.30f;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (!dx && !dz) continue;
                const int jx = ix + dx, jz = iz + dz;
                if (jx < 0 || jz < 0 || jx >= nx || jz >= nz) continue;
                const bool nearStart = startOverlaps && glm::distance(glm::vec2(worldOf(jx, jz).x, worldOf(jx, jz).z), glm::vec2(start.x, start.z)) < 0.30f;
                if (!(nearStart && inStartBlob) && !freeCell(jx, jz)) continue;
                if (dx && dz && (!freeCell(ix + dx, iz) || !freeCell(ix, iz + dz)) && !nearStart) continue;   // sin cortar esquinas
                const int jd = jz * nx + jx;
                const float nd = d + cell * ((dx && dz) ? 1.41421f : 1.0f);
                if (nd < g[jd]) { g[jd] = nd; parent[jd] = id; open.push({ nd, jd }); }
            }
    }
    float bestCost = 1e9f;
    int bestCell = -1;
    glm::vec3 bestStand(0.0f);
    for (const auto& [c, penalty] : stands)
    {
        const glm::ivec2 cc = cellOf(c);
        if (cc.x < 0 || cc.y < 0 || cc.x >= nx || cc.y >= nz) continue;
        const int id = cc.y * nx + cc.x;
        if (g[id] > 1e8f || !space.freeAt(c) || !slideFree(c)) continue;
        if (g[id] + penalty < bestCost) { bestCost = g[id] + penalty; bestCell = id; bestStand = c; }
    }
    if (bestCell < 0) return out;
    // Camino de celdas y "tirar del hilo": quedan solo los vértices necesarios para rodear los muebles
    std::vector<glm::vec3> cells;
    for (int id = bestCell; id >= 0; id = parent[id]) cells.push_back(worldOf(id % nx, id / nx));
    std::reverse(cells.begin(), cells.end());
    cells.front() = start;
    cells.back() = bestStand;
    if (cells.size() < 2) cells.push_back(bestStand);   // el asiento libre más cercano está en la misma celda
    std::vector<glm::vec3> pts{ start };
    size_t k = 0;
    while (k + 1 < cells.size())
    {
        size_t far = k + 1;
        for (size_t m = cells.size() - 1; m > k + 1; --m)
            if (space.segmentFree(cells[k], cells[m], k == 0 && startOverlaps)) { far = m; break; }
        pts.push_back(cells[far]);
        k = far;
    }
    out.found = true;
    out.stand = bestStand;
    out.via.assign(pts.begin() + 1, pts.end() - 1);
    return out;
}
