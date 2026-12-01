// Pose de los 5 integrantes con el skinning real del motor (misma matemática que model.vert):
//  1) orientación: al avanzar hacia +X los pies (dedos) apuntan hacia +X;
//  2) sentado: la cadera apoya en el asiento y los zapatos llegan al piso;
//  3) huella corporal al caminar (manos incluidas) ≤ radio de colisión usado por el motor.
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Platform.h"
#include "core/PlayerCollision.h"
#include "nav/Avatar.h"
#include "sim/CrowdSimulator.h"

#include <map>
#include <algorithm>
#include <iterator>
#include <cmath>
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::cout << "  [FAIL] " << msg << "\n"; ++fails; } else std::cout << "  [OK]   " << msg << "\n"; } while (0)

int main()
{
    grafik::enterProjectRoot();
    if (!grafik::initGlfw()) return 1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* w = glfwCreateWindow(64, 64, "pose", nullptr, nullptr);
    if (!w) { std::cout << "[SKIP] sin contexto GL\n"; return 0; }
    glfwMakeContextCurrent(w);
    gladLoadGL(glfwGetProcAddress);

    // Penetración de manos/antebrazos en muslos y canillas en la pose actual (celdas de 2.5 cm en planta). La cadera
    // no entra: con la mano colgando al costado, la columna vertical de la pelvis la cuenta como "dentro" sin estarlo
    auto handPenetration = [](Avatar& av, const Model& model) {
        const auto& bm = model.getBoneInfoMap();
        auto idOf = [&](const std::string& b) { auto it = bm.find(b); return it == bm.end() ? -100 : it->second.id; };
        const int body[] = { idOf("thigh.L"), idOf("thigh.R"), idOf("shin.L"), idOf("shin.R") };
        const int arm[] = { idOf("hand.L"), idOf("hand.R"), idOf("forearm.L"), idOf("forearm.R") };
        std::map<std::pair<int, int>, std::pair<float, float>> cells;
        std::vector<glm::vec3> pts;
        for (const auto& mesh : model.meshes)
            for (const auto& v : mesh.vertices)
            {
                int d = -1; float b = 0.0f;
                for (int k = 0; k < MAX_BONE_INFLUENCE; ++k) if (v.Weights[k] > b) { b = v.Weights[k]; d = v.BoneIDs[k]; }
                const glm::vec3 q = av.skinnedWorldPosition(v);
                if (std::find(std::begin(body), std::end(body), d) != std::end(body))
                {
                    auto& c = cells.try_emplace({ (int)std::floor(q.x / 0.025f), (int)std::floor(q.z / 0.025f) }, std::make_pair(1e9f, -1e9f)).first->second;
                    c.first = std::min(c.first, q.y); c.second = std::max(c.second, q.y);
                }
                else if (std::find(std::begin(arm), std::end(arm), d) != std::end(arm)) pts.push_back(q);
            }
        float pen = 0.0f;
        for (const auto& q : pts)
        {
            const auto it = cells.find({ (int)std::floor(q.x / 0.025f), (int)std::floor(q.z / 0.025f) });
            if (it != cells.end() && q.y < it->second.second - 0.01f && q.y > it->second.first + 0.01f)
                pen = std::max(pen, std::min(it->second.second - q.y, q.y - it->second.first));
        }
        return pen;
    };
    const char* names[] = { "Joserh Kent", "Jean Pierre", "Joaquin Charcape", "Alex Velasquez", "Arnold Vasquez" };
    float worstReach = 0.0f, worstSide = 0.0f, worstFwd = 0.0f;
    {
        for (const char* nm : names)
        {
            std::cout << "\n" << nm << "\n";
            Avatar av(nm, glm::vec3(1.0f), 1.3f, 0.0f);
            auto model = av.getModel();
            if (!model) { CHECK(false, "modelo cargado"); continue; }

            // 1) Orientación al caminar hacia +X (lo mismo que hace la app con driveFromAgent)
            for (int f = 0; f < 90; ++f) av.driveFromAgent(glm::vec3(0.0f), glm::vec3(1.3f, 0.0f, 0.0f), false, 1.0f / 60.0f);
            glm::vec3 fl, tl, fr, tr;
            const bool ok = av.boneWorldPosition("foot.L", fl) && av.boneWorldPosition("Toe_L", tl) &&
                            av.boneWorldPosition("foot.R", fr) && av.boneWorldPosition("Toe_R", tr);
            glm::vec3 toe = (tl - fl) + (tr - fr);
            toe.y = 0.0f;
            const float facing = ok ? glm::normalize(toe).x : -2.0f;
            CHECK(facing > 0.8f, "camina mirando hacia donde avanza (cos = " + std::to_string(facing) + ")");

            // 3) Huella al caminar: distancia horizontal máxima de cualquier vértice al eje del cuerpo
            float reach = 0.0f, reachSide = 0.0f, reachFwd = 0.0f;
            for (int f = 0; f < 60; ++f)
            {
                av.driveFromAgent(glm::vec3(0.0f), glm::vec3(1.3f, 0.0f, 0.0f), false, 1.0f / 30.0f);
                for (const auto& mesh : model->meshes)
                    for (size_t i = 0; i < mesh.vertices.size(); i += 7)
                    {
                        const glm::vec3 p = av.skinnedWorldPosition(mesh.vertices[i]);
                        if (p.y < 0.75f) continue;   // tren superior (torso, brazos, manos): lo que roza los muros; la zancada se mide aparte
                        reach = std::max(reach, std::hypot(p.x, p.z));
                        reachSide = std::max(reachSide, std::abs(p.z));
                        reachFwd = std::max(reachFwd, std::abs(p.x));
                    }
            }
            worstReach = std::max(worstReach, reach);
            worstSide = std::max(worstSide, reachSide);
            std::cout << "       tren superior al caminar: radio max " << reach << " m, lateral " << reachSide << " m, adelante/atras " << reachFwd << " m\n";

            // 3b) Muro de frente: el jugador empuja hacia +X y PlayerCollision no deja avanzar (desplazamiento 0).
            // Con braceo de captura la mano llega a ~0.45 m al caminar libre; contra un muro el integrante debe
            // quedarse quieto (sin caminar en el sitio) y con las manos dentro de la caja.
            float blockedFwd = 0.0f;
            for (int f = 0; f < 45; ++f)
            {
                av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 30.0f, glm::vec3(1.0f, 0.0f, 0.0f));
                if (f < 15) continue;   // fundido de 0.2 s de la marcha al reposo
                for (const auto& mesh : model->meshes)
                    for (size_t i = 0; i < mesh.vertices.size(); i += 7)
                    {
                        const glm::vec3 p = av.skinnedWorldPosition(mesh.vertices[i]) - av.transform.Position;
                        if (p.y < 0.75f) continue;
                        blockedFwd = std::max(blockedFwd, p.x);   // solo hacia el muro (+X)
                    }
            }
            av.isManualControlled = false;
            worstFwd = std::max(worstFwd, blockedFwd);
            std::cout << "       empujando contra un muro de frente: manos a " << blockedFwd << " m del eje\n";

            // 2) Sentado en una carpeta de piso 3: superficie a 8.47 m, mirando hacia +X
            const float floorY = 8.0f, seatH = 0.47f;
            // Llega caminando y queda de pie a ~0.7 m del asiento (como al pulsar Q en la app)
            av.transform.Position = glm::vec3(5.6f, floorY, 3.3f);
            av.isManualControlled = true;
            for (int f = 0; f < 20; ++f) av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
            glm::vec3 headStand;
            av.boneWorldPosition("head", headStand);
            av.sitOnSeatSurface(glm::vec3(5.0f, floorY + seatH, 3.0f), Avatar::yawForDirection(glm::vec3(1, 0, 0)), seatH);
            // Transición fotograma a fotograma: sin teletransporte, pies sobre el piso, cadera nunca bajo el asiento
            {
                float worstJump = 0.0f, worstSole = 0.0f, worstHip = 1e9f, seatPen = 0.0f, handPen = 0.0f;
                glm::vec3 pv0;
                av.boneWorldPosition("pelvis", pv0);
                const float pelvisStand = pv0.y;
                glm::vec3 prev = av.transform.Position;
                for (int f = 0; f < 120; ++f)
                {
                    av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                    worstJump = std::max(worstJump, glm::distance(prev, av.transform.Position));
                    prev = av.transform.Position;
                    glm::vec3 fl, fr, pv;
                    av.boneWorldPosition("foot.L", fl);
                    av.boneWorldPosition("foot.R", fr);
                    av.boneWorldPosition("pelvis", pv);
                    worstSole = std::min(worstSole, std::min(fl.y, fr.y) - floorY);
                    if (av.inSitTransition()) worstHip = std::min(worstHip, pv.y - (floorY + seatH));
                    // Con la cadera ya 12 cm más abajo el muslo está inclinado: tramo en que la mano se metía en él
                    if (f % 3 == 0 && pv.y < pelvisStand - 0.12f) handPen = std::max(handPen, handPenetration(av, *model));
                    // Interior del asiento (0.34 x 0.34 m: el asiento de 0.42 m menos 4 cm de filo, donde apoyan el hueco
                    // de la rodilla y la cara inferior del muslo al estar sentado): ningún vértice dentro
                    if (f % 4 == 0)
                        for (const auto& mesh : model->meshes)
                            for (size_t i = 0; i < mesh.vertices.size(); i += 2)
                            {
                                const glm::vec3 q = av.skinnedWorldPosition(mesh.vertices[i]);
                                if (std::abs(q.x - 5.0f) < 0.17f && std::abs(q.z - 3.0f) < 0.17f && q.y > floorY + 0.05f && q.y < floorY + seatH)
                                    seatPen = std::max(seatPen, (floorY + seatH) - q.y);
                            }
                }
                CHECK(seatPen < 0.02f, "durante la transicion el cuerpo no atraviesa la silla (" + std::to_string(std::max(seatPen, 0.0f)) + " m)");
                CHECK(worstJump < 0.05f, "al sentarse no hay saltos de la raiz (max " + std::to_string(worstJump) + " m por fotograma)");
                CHECK(worstSole > -0.01f, "al sentarse los tobillos no bajan del piso (" + std::to_string(worstSole) + " m)");
                CHECK(worstHip > 0.03f, "durante la transicion la cadera nunca atraviesa el asiento (+" + std::to_string(worstHip) + " m)");
                CHECK(!av.inSitTransition() && av.isSitting, "la transicion termina sentado");
                CHECK(handPen < 0.015f, "al sentarse las manos no atraviesan los muslos (" + std::to_string(handPen) + " m)");
            }
            glm::vec3 pelvis, knee;
            av.boneWorldPosition("pelvis", pelvis);
            av.boneWorldPosition("shin.L", knee);
            float minY = 1e9f;
            for (const auto& mesh : model->meshes)
                for (size_t i = 0; i < mesh.vertices.size(); i += 3) minY = std::min(minY, av.skinnedWorldPosition(mesh.vertices[i]).y);
            const float hip = pelvis.y - (floorY + seatH);
            CHECK(hip > 0.05f && hip < 0.20f, "articulacion de la cadera sobre el asiento, gluteos apoyados (+" + std::to_string(hip) + " m)");
            CHECK(std::abs(minY - floorY) < 0.07f, "zapatos en el piso (desfase " + std::to_string(minY - floorY) + " m)");
            CHECK(knee.x > pelvis.x + 0.25f, "rodillas hacia el frente del asiento");
            // Brazos sentado: la mano por delante del codo (codo doblado hacia adelante, no al revés) y sobre el muslo
            for (const char* sd : { "L", "R" })
            {
                glm::vec3 sh, el, ha;
                av.boneWorldPosition(std::string("upper_arm.") + sd, sh);
                av.boneWorldPosition(std::string("forearm.") + sd, el);
                av.boneWorldPosition(std::string("hand.") + sd, ha);
                CHECK(ha.x > el.x + 0.08f && ha.x > pelvis.x + 0.12f && el.y < sh.y - 0.15f && std::abs(ha.y - pelvis.y) < 0.2f,
                      std::string("sentado: mano ") + sd + " delante, sobre el muslo (mano " + std::to_string(ha.x - pelvis.x) + " m adelante)");
            }
            // Sentado: ningún vértice de mano o antebrazo dentro del muslo (más de 1 cm)
            {
                const auto& bm = model->getBoneInfoMap();
                auto idOf = [&](const std::string& b) { auto it = bm.find(b); return it == bm.end() ? -100 : it->second.id; };
                const int legIds[] = { idOf("thigh.L"), idOf("thigh.R"), idOf("shin.L"), idOf("shin.R") };
                const int armIds[] = { idOf("hand.L"), idOf("hand.R"), idOf("forearm.L"), idOf("forearm.R") };
                auto dominant = [](const Vertex& v) { int d = -1; float b = 0.0f; for (int k = 0; k < MAX_BONE_INFLUENCE; ++k) if (v.Weights[k] > b) { b = v.Weights[k]; d = v.BoneIDs[k]; } return d; };
                std::map<std::pair<int, int>, std::pair<float, float>> legCells;   // celda 2.5 cm -> (minY, maxY)
                std::vector<glm::vec3> arm;
                for (const auto& mesh : model->meshes)
                    for (const auto& v : mesh.vertices)
                    {
                        const int d = dominant(v);
                        const glm::vec3 q = av.skinnedWorldPosition(v);
                        if (std::find(std::begin(legIds), std::end(legIds), d) != std::end(legIds))
                        {
                            auto& c = legCells.try_emplace({ (int)std::floor(q.x / 0.025f), (int)std::floor(q.z / 0.025f) }, std::make_pair(1e9f, -1e9f)).first->second;
                            c.first = std::min(c.first, q.y); c.second = std::max(c.second, q.y);
                        }
                        else if (std::find(std::begin(armIds), std::end(armIds), d) != std::end(armIds)) arm.push_back(q);
                    }
                float pen = 0.0f;
                for (const auto& q : arm)
                {
                    const auto it = legCells.find({ (int)std::floor(q.x / 0.025f), (int)std::floor(q.z / 0.025f) });
                    if (it != legCells.end() && q.y < it->second.second && q.y > it->second.first) pen = std::max(pen, it->second.second - q.y);
                }
                float gap = 1e9f;   // separación mínima palma-muslo: apoyada, no flotando
                for (const auto& q : arm)
                {
                    const auto it = legCells.find({ (int)std::floor(q.x / 0.025f), (int)std::floor(q.z / 0.025f) });
                    if (it != legCells.end()) gap = std::min(gap, q.y - it->second.second);
                }
                CHECK(gap < 0.04f, "sentado: las manos se apoyan sobre los muslos (separacion " + std::to_string(gap) + " m)");
                CHECK(pen < 0.01f, "sentado: las manos no atraviesan los muslos (penetracion " + std::to_string(pen) + " m)");
            }
            // Giro de 180° (llega de frente al asiento): gira siempre hacia el mismo lado, sin ir y volver, y rápido
            {
                av.standUp();
                for (int f = 0; f < 90; ++f) av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                glm::vec3 restLeft, restRight;
                const bool hasRestFeet = av.boneWorldPosition("foot.L", restLeft) &&
                                         av.boneWorldPosition("foot.R", restRight);
                CHECK(hasRestFeet, "tobillos disponibles para medir pasos");
                const float ankleRest = hasRestFeet
                    ? std::max(restLeft.y, restRight.y) - av.transform.Position.y
                    : 0.13f;
                av.transform.Position = glm::vec3(5.55f, floorY, 3.05f);
                av.transform.Rotation.y = Avatar::yawForDirection(glm::vec3(-1, 0, 0));   // mirando al asiento
                av.sitOnSeatSurface(glm::vec3(5.0f, floorY + seatH, 3.0f), Avatar::yawForDirection(glm::vec3(1, 0, 0)), seatH);
                float prevYaw = av.transform.Rotation.y, sign = 0.0f, headSway = 0.0f, footLift = 0.0f;
                bool monotonic = true;
                int frames = 0;
                while (av.inSitTransition() && frames < 300)
                {
                    av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                    glm::vec3 hd, fl, fr, pv;
                    av.boneWorldPosition("head", hd);
                    av.boneWorldPosition("pelvis", pv);
                    av.boneWorldPosition("foot.L", fl);
                    av.boneWorldPosition("foot.R", fr);
                    if (av.getAnimator().getCurrentClipName() != "sit")   // aún de pie (girando): cabeza sobre la pelvis
                    {
                        const glm::vec3 fwd(-std::sin(glm::radians(av.transform.Rotation.y)), 0.0f, -std::cos(glm::radians(av.transform.Rotation.y)));
                        const glm::vec3 side(-fwd.z, 0.0f, fwd.x);
                        headSway = std::max(headSway, std::abs(glm::dot(hd - pv, side)));
                        footLift = std::max(footLift, std::max(fl.y, fr.y) - (floorY + ankleRest));
                    }
                    float d = av.transform.Rotation.y - prevYaw;
                    while (d > 180.0f) d -= 360.0f;
                    while (d < -180.0f) d += 360.0f;
                    if (std::abs(d) > 0.05f) { if (sign == 0.0f) sign = d > 0 ? 1.0f : -1.0f; else if (d * sign < 0.0f) monotonic = false; }
                    prevYaw = av.transform.Rotation.y;
                    ++frames;
                }
                CHECK(monotonic, "al girar para sentarse gira hacia un solo lado (sin vaiven)");
                CHECK(frames / 60.0f < 1.5f, "girar 180 y sentarse dura " + std::to_string(frames / 60.0f) + " s (natural: < 1.5 s)");
                CHECK(av.isSitting, "despues del giro queda sentado");
                CHECK(headSway < 0.06f, "al girar la cabeza no se ladea (" + std::to_string(headSway) + " m)");
                CHECK(footLift > 0.03f, "al girar da pasos (levanta el pie " + std::to_string(footLift) + " m)");
            }
            // Ya de espaldas a la banca y cerca: se sienta desde ahí, sin "imán", y donde está a lo largo de la banca
            {
                av.standUp();
                for (int f = 0; f < 90; ++f) av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                const glm::vec3 start(5.40f, floorY, 3.15f);   // 40 cm delante, 15 cm corrido a lo largo de la banca
                av.transform.Position = start;
                av.transform.Rotation.y = Avatar::yawForDirection(glm::vec3(1, 0, 0));
                av.sitOnSeatSurface(glm::vec3(5.0f, floorY + seatH, 3.0f), Avatar::yawForDirection(glm::vec3(1, 0, 0)), seatH, 0.20f);
                float pull = 0.0f;
                int frames = 0;
                while (av.inSitTransition() && frames < 300)
                {
                    const glm::vec3 before = av.transform.Position;
                    av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                    // Fase de acercamiento (antes de empezar a bajar): ahí estaba el "imán"
                    if (av.getAnimator().getCurrentClipName() != "sit") pull = std::max(pull, glm::distance(glm::vec2(av.transform.Position.x, av.transform.Position.z), glm::vec2(start.x, start.z)));
                    (void)before;
                    ++frames;
                }
                CHECK(pull < 0.02f, "de espaldas y cerca: no lo jala hacia un punto fijo (se movio " + std::to_string(pull) + " m antes de bajar)");
                CHECK(std::abs(av.transform.Position.z - 3.15f) < 0.02f, "en la banca se sienta donde esta (desfase " + std::to_string(av.transform.Position.z - 3.15f) + " m)");
                CHECK(frames / 60.0f < 0.8f, "ya en posicion se sienta en " + std::to_string(frames / 60.0f) + " s");
            }

            // Levantarse: tambien sin saltos y termina de pie a la altura de antes
            {
                av.standUp();
                float worstJump = 0.0f;
                glm::vec3 prev = av.transform.Position;
                float upPen = 0.0f;
                for (int f = 0; f < 90; ++f)
                {
                    av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                    worstJump = std::max(worstJump, glm::distance(prev, av.transform.Position));
                    prev = av.transform.Position;
                    glm::vec3 pu;
                    av.boneWorldPosition("pelvis", pu);
                    if (f % 3 == 0 && pu.y < headStand.y - 0.70f) upPen = std::max(upPen, handPenetration(av, *model));
                }
                CHECK(upPen < 0.015f, "al levantarse las manos no atraviesan los muslos (" + std::to_string(upPen) + " m)");
                glm::vec3 headUp;
                av.boneWorldPosition("head", headUp);
                CHECK(worstJump < 0.05f, "al levantarse no hay saltos (max " + std::to_string(worstJump) + " m por fotograma)");
                CHECK(!av.inSitTransition() && std::abs(headUp.y - headStand.y) < 0.03f, "termina de pie (cabeza " + std::to_string(headUp.y - headStand.y) + " m)");
                av.isManualControlled = false;
            }

            // 4) Agachado (Ctrl): pies en el piso, cabeza más baja, rodillas al frente y sin escalar el modelo
            {
                av.transform.Position = glm::vec3(0.0f);
                av.isManualControlled = true;
                for (int f = 0; f < 30; ++f) av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                glm::vec3 head0, footL0;
                av.boneWorldPosition("head", head0);
                av.boneWorldPosition("foot.L", footL0);
                av.setCrouch(true);
                for (int f = 0; f < 60; ++f) av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                glm::vec3 head1, footL1, kneeL, pel;
                av.boneWorldPosition("head", head1);
                av.boneWorldPosition("foot.L", footL1);
                av.boneWorldPosition("shin.L", kneeL);
                av.boneWorldPosition("pelvis", pel);
                float minYc = 1e9f;
                for (const auto& mesh : model->meshes)
                    for (size_t i = 0; i < mesh.vertices.size(); i += 3) minYc = std::min(minYc, av.skinnedWorldPosition(mesh.vertices[i]).y);
                const glm::vec3 fwd = glm::vec3(-std::sin(glm::radians(av.transform.Rotation.y)), 0.0f, -std::cos(glm::radians(av.transform.Rotation.y)));
                CHECK(head0.y - head1.y > 0.22f, "agachado: la cabeza baja " + std::to_string(head0.y - head1.y) + " m");
                CHECK(glm::distance(footL0, footL1) < 0.03f, "agachado: el pie queda plantado (se movio " + std::to_string(glm::distance(footL0, footL1)) + " m)");
                CHECK(std::abs(minYc) < 0.06f, "agachado: suelas en el piso (desfase " + std::to_string(minYc) + " m)");
                CHECK(glm::dot(kneeL - pel, fwd) > 0.15f, "agachado: rodillas hacia el frente");
                CHECK(std::abs(av.transform.Scale.y - av.transform.Scale.x) < 1e-4f, "agachado: el modelo no se escala");
                av.setCrouch(false);
                for (int f = 0; f < 60; ++f) av.applyManualLocomotion(glm::vec3(0.0f), 1.0f / 60.0f, glm::vec3(0.0f));
                glm::vec3 head2;
                av.boneWorldPosition("head", head2);
                CHECK(std::abs(head2.y - head0.y) < 0.02f, "al soltar Ctrl se incorpora por completo");
                av.isManualControlled = false;
            }
        }
    }
    PlayerCollision pc;
    // La caja de colisión es un prisma de semiancho r alineado a los ejes: al avanzar por un pasillo cubre
    // el alcance lateral y el frontal por separado.
    std::cout << "\nSemiancho de colision del integrante: " << pc.avatarBodyRadius << " m; tren superior: lateral " << worstSide
              << " m, frontal contra un muro " << worstFwd << " m (radial " << worstReach << " m)\n";
    CHECK(pc.avatarBodyRadius >= worstSide, "la caja cubre manos y brazos de lado (pasillos, marcos de puerta)");
    CHECK(pc.avatarBodyRadius >= worstFwd, "la caja cubre las manos al empujar contra un muro de frente");
    CHECK(2.0f * pc.avatarBodyRadius < 0.85f, "el integrante sigue cabiendo por puertas de 0.9 m");
    Avatar::cleanupStaticBuffers();
    glfwDestroyWindow(w);
    glfwTerminate();
    std::cout << (fails ? "\nTEST_AVATAR_POSE: HAY FALLOS\n" : "\nTEST_AVATAR_POSE: TODAS LAS PRUEBAS PASARON\n");
    return fails ? 1 : 0;
}
