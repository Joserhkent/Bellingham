#pragma once

class Model;

// Visemas procedurales. Las shape keys viseme_* de los GLB del equipo desplazan media cabeza en bloque (hasta 43 mm,
// sin difuminado y con el eje de profundidad invertido), y la cara se parte al hablar. Los GLB no se modifican: al
// cargar el modelo se sustituyen esos deltas por un campo de desplazamiento suave centrado en la boca, con los dos
// ejes que usan los rigs de videojuegos (JALI, Edwards et al. 2016): mandíbula y labios, por separado.
namespace FaceVisemes
{
    // Devuelve false (y no cambia nada) si el modelo no tiene labios identificables por material.
    bool rebuild(Model& model);
}
