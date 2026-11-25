#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in vec3 VertexColor;
in vec4 FragPosLightSpace;
in mat3 TBN;

out vec4 FragColor;

struct DirectionalLight
{
    vec3 direction;
    vec3 color;
    float ambientIntensity;
    float diffuseIntensity;
    float specularIntensity;
    bool enabled;
};

struct PointLight
{
    vec3 position;
    vec3 color;
    float constant;
    float linear;
    float quadratic;
    float radius;
    float ambientIntensity;
    float diffuseIntensity;
    float specularIntensity;
    bool enabled;
};

struct SpotLight
{
    vec3 position;
    vec3 direction;
    vec3 color;
    float cutOff;
    float outerCutOff;
    float constant;
    float linear;
    float quadratic;
    float ambientIntensity;
    float diffuseIntensity;
    float specularIntensity;
    bool enabled;
};

struct Material
{
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

#define MAX_POINT_LIGHTS 4
uniform DirectionalLight dirLight;
uniform int u_NumPointLights;
uniform PointLight pointLights[MAX_POINT_LIGHTS];
uniform PointLight pointLight;
uniform SpotLight spotLight;
uniform Material material;

uniform sampler2D texture_diffuse1;
uniform sampler2D texture_specular1;
uniform sampler2D normalMap;
uniform sampler2D roughnessMap;
uniform sampler2D shadowMap;

uniform bool hasTexture;
uniform bool hasSpecularMap;
uniform bool hasNormalMap;
uniform bool u_AlphaMask;      // glTF alphaMode MASK (cejas, pestañas, cabello)
uniform float u_AlphaCutoff;
uniform bool hasRoughnessMap;
uniform bool u_NormalMapsOff;      // interruptores del Inspector (por defecto, mapas activos)
uniform bool u_RoughnessMapsOff;
uniform bool isSelected;
uniform vec3 tintColor;
uniform vec3 viewPos;

// 0 = Phong, 1 = Blinn-Phong
uniform int u_LightingModel;

// Sombras
uniform bool u_ShadowsEnabled;
uniform float u_ShadowBias;

// Iluminación dinámica de emergencia y corte de energía (Blackout)
uniform bool u_EmergencyActive;
uniform vec3 u_EmergencyColor;
uniform float u_EmergencyStrobeFreq;
uniform float u_EmergencyIntensity;
uniform float u_Time;
uniform bool u_Blackout;
uniform bool u_GammaCorrection;
uniform int u_ToneMap;        // 0: gamma 2.2; 1: AgX (transformada de vista por defecto de Blender 4.x)
uniform float u_Exposure;     // EV: el color lineal se multiplica por 2^EV antes de la transformada
uniform vec2 u_Resolution;
uniform bool u_VignetteEnabled;
uniform bool u_HideRoof;

// Luminarias de emergencia autónomas (batería): no dependen de la red eléctrica, sobreviven al apagón
#define MAX_EMERGENCY_LIGHTS 12
uniform bool u_EmergencyLightsOn;
uniform int u_NumEmergencyLights;
uniform vec3 u_EmergencyLightPos[MAX_EMERGENCY_LIGHTS];
uniform vec3 u_EmergencyLightColor;

// Humo del incendio: mismo modelo que HazardState::smokeAt (perfil 1 - x² y propagación vertical)
uniform bool u_SmokeActive;
uniform vec3 u_SmokeOrigin;
uniform float u_SmokeRadius;
uniform float u_SmokeOtherFloors;
uniform float u_SmokeExtinction;   // coeficiente de extinción a densidad 1 (1/m)

int floorFromHeight(float y) { return y < 2.0 ? 1 : (y < 6.0 ? 2 : 3); }

float smokeAt(vec3 p)
{
    if (!u_SmokeActive || u_SmokeRadius <= 0.0) return 0.0;
    int ff = floorFromHeight(u_SmokeOrigin.y);
    int pf = floorFromHeight(p.y);
    // La capa de humo ocupa el volumen del piso (losa a techo, 3.6 m); fuera del edificio no hay humo
    float floorBase = 4.0 * float(pf - 1);
    if (p.y < floorBase - 0.3 || p.y > floorBase + 3.6) return 0.0;
    float vertical = 1.0;
    if (pf != ff)
    {
        vertical = (pf > ff ? 1.0 : 0.4) * u_SmokeOtherFloors / float(abs(pf - ff));
        if (vertical <= 0.0) return 0.0;
    }
    float d = length(p.xz - u_SmokeOrigin.xz);
    if (d > u_SmokeRadius) return 0.0;
    float x = d / max(u_SmokeRadius, 0.01);
    return clamp((1.0 - x * x) * vertical, 0.0, 1.0);
}

// AgX (aproximación polinómica de Benjamin Wrensch de la transformada de Troy Sobotka usada por Blender)
vec3 agxContrast(vec3 x)
{
    vec3 x2 = x * x;
    vec3 x4 = x2 * x2;
    return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}
vec3 agxDisplay(vec3 c)
{
    const mat3 inset = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
                            0.0784335999999992, 0.878468636469772, 0.0784336,
                            0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const mat3 outset = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
                             -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
                             -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float minEv = -12.47393, maxEv = 4.026069;
    vec3 v = inset * max(c, vec3(1e-10));
    v = (clamp(log2(v), minEv, maxEv) - minEv) / (maxEv - minEv);
    return clamp(outset * agxContrast(v), 0.0, 1.0);   // ya codificado para pantalla sRGB
}

vec3 toLinear(vec3 c) { return u_GammaCorrection ? pow(c, vec3(2.2)) : c; }

// Función para calcular sombras con PCF (Percentage Closer Filtering)
float CalcShadow(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir)
{
    if (!u_ShadowsEnabled) return 0.0;

    // Transformación a coordenadas normalizadas del dispositivo (NDC) [-1, 1]
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    // Transformar a rango de textura de profundidad [0, 1]
    projCoords = projCoords * 0.5 + 0.5;

    // Si el fragmento se sale del frustum de la luz, no proyectar sombra
    if (projCoords.z > 1.0) return 0.0;

    // Sesgo adaptativo según ángulo del rayo incidente para prevenir shadow acne
    float bias = max(u_ShadowBias * (1.0 - dot(normal, lightDir)), u_ShadowBias * 0.15);

    // Suavizado PCF (filtro kernel 3x3)
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;
    return shadow;
}

// Cálculo del factor especular (Phong vs Blinn-Phong)
// Documentación del exponente:
// En Blinn-Phong, el ángulo entre N y el Halfway Vector H es la mitad del ángulo entre R y V en Phong.
// Se aplica un factor multiplicador de 2.0x sobre shininess para que el tamaño visual del reflejo especular
// sea equivalente entre ambos modelos matemáticos.
float CalcSpecularFactor(vec3 lightDir, vec3 normal, vec3 viewDir, float shininess)
{
    if (u_LightingModel == 1)
    {
        // BLINN-PHONG: Vector a medio camino (Halfway Vector)
        // H = normalize(L + V)
        // I_spec = (N · H)^(shininess * 2.0)
        vec3 halfwayDir = normalize(lightDir + viewDir);
        return pow(max(dot(normal, halfwayDir), 0.0), shininess * 2.0);
    }
    else
    {
        // PHONG: Vector reflejado
        // R = reflect(-L, N)
        // I_spec = (R · V)^shininess
        vec3 reflectDir = reflect(-lightDir, normal);
        return pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    }
}

// Luz Direccional
vec3 CalcDirLight(DirectionalLight light, vec3 normal, vec3 viewDir, float shadow, vec3 diffColor, vec3 specColor, float shininess)
{
    if (!light.enabled) return vec3(0.0);

    vec3 lightDir = normalize(-light.direction);

    // Ambiental
    vec3 ambient = light.ambientIntensity * light.color * diffColor * material.ambient;

    // Difusa (Lambertian)
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = light.diffuseIntensity * diff * light.color * diffColor * material.diffuse;

    // Especular: Se anula estrictamente si N · L <= 0 (la superficie da la espalda a la luz)
    float spec = (diff > 0.0) ? CalcSpecularFactor(lightDir, normal, viewDir, shininess) : 0.0;
    vec3 specular = light.specularIntensity * spec * light.color * specColor * material.specular;

    return ambient + (1.0 - shadow) * (diffuse + specular);
}

// Luz Puntual (Atenuación cuadrática con límite de radio interior y ventana suave para evitar fuga a través de paredes)
vec3 CalcPointLight(PointLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 diffColor, vec3 specColor, float shininess)
{
    if (!light.enabled) return vec3(0.0);

    vec3 lightDir = normalize(light.position - fragPos);
    float distance = length(light.position - fragPos);

    // Limitación estricta de radio configurable por luz para que no traspase a salas adyacentes
    float r = (light.radius > 0.0) ? light.radius : 8.0;
    if (distance >= r) return vec3(0.0);

    // Ventana de atenuación suave de cuarto orden (windowed smooth falloff)
    float windowFactor = clamp(1.0 - pow(distance / r, 4.0), 0.0, 1.0);
    float attenuation = (1.0 / (light.constant + light.linear * distance + light.quadratic * (distance * distance))) * (windowFactor * windowFactor);

    // Ambiental
    vec3 ambient = light.ambientIntensity * light.color * diffColor * material.ambient;

    // Difusa
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = light.diffuseIntensity * diff * light.color * diffColor * material.diffuse;

    // Especular: Se anula si N · L <= 0
    float spec = (diff > 0.0) ? CalcSpecularFactor(lightDir, normal, viewDir, shininess) : 0.0;
    vec3 specular = light.specularIntensity * spec * light.color * specColor * material.specular;

    return (ambient + diffuse + specular) * attenuation;
}

// Luz Focal (Spotlight con cono suave)
vec3 CalcSpotLight(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 diffColor, vec3 specColor, float shininess)
{
    if (!light.enabled) return vec3(0.0);

    vec3 lightDir = normalize(light.position - fragPos);
    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * (distance * distance));

    // Intensidad angular del cono
    float theta = dot(lightDir, normalize(-light.direction));
    float epsilon = cos(radians(light.cutOff)) - cos(radians(light.outerCutOff));
    float intensity = clamp((theta - cos(radians(light.outerCutOff))) / epsilon, 0.0, 1.0);

    // Ambiental
    vec3 ambient = light.ambientIntensity * light.color * diffColor * material.ambient;

    // Difusa
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = light.diffuseIntensity * diff * light.color * diffColor * material.diffuse;

    // Especular: Se anula si N · L <= 0
    float spec = (diff > 0.0) ? CalcSpecularFactor(lightDir, normal, viewDir, shininess) : 0.0;
    vec3 specular = light.specularIntensity * spec * light.color * specColor * material.specular;

    return (ambient + diffuse + specular) * attenuation * intensity;
}

void main()
{
    // Descarte de techo para modo de corte arquitectónico / casa de muñecas (Piso 3 a y=8.0, Techo a y=12.0)
    if (u_HideRoof && FragPos.y > 11.60)
    {
        discard;
    }

    if (u_AlphaMask && hasTexture && texture(texture_diffuse1, TexCoords).a < u_AlphaCutoff)
    {
        discard;
    }

    vec3 norm = normalize(Normal);
    // Perturbación de normal mediante Normal Mapping en espacio tangente
    if (hasNormalMap && !u_NormalMapsOff)
    {
        vec3 nMap = texture(normalMap, TexCoords).rgb;
        nMap = normalize(nMap * 2.0 - 1.0);
        norm = normalize(TBN * nMap);
    }

    vec3 viewDir = normalize(viewPos - FragPos);

    // Muestreo o cálculo del color difuso
    // Los colores de material de glTF/MTL (baseColorFactor, Kd) y los colores de vértice ya están en espacio
    // LINEAL (es el valor de Base Color de Blender); solo las texturas vienen codificadas en sRGB.
    vec3 diffColor = VertexColor;
    if (hasTexture)
    {
        diffColor = toLinear(texture(texture_diffuse1, TexCoords).rgb);
    }
    diffColor *= tintColor;

    // Muestreo o estimación del color especular
    vec3 specColor = vec3(1.0);
    if (hasSpecularMap)
    {
        specColor = texture(texture_specular1, TexCoords).rgb;
    }

    // Exponente de brillo especular modulado por mapa de rugosidad
    // Convención PBR / Microfacetas:
    // 1. 'roughness' en textura es rugosidad perceptual r in [0, 1].
    // 2. Rugosidad física real: alpha_real = r^2.
    // 3. alpha_real^2 = r^4.
    // 4. Mínimo estricto de rugosidad r_min = 0.05 (alpha_min = 0.0025) para prevenir división por cero o exponentes astronómicos.
    // 5. Exponente equivalente Phong: s_phong = 2.0 / (r^4) - 2.0.
    // 6. En Blinn-Phong se aplica el factor 2.0x sobre s_phong en CalcSpecularFactor() debido a que el ángulo (N·H)
    //    es la mitad del ángulo de reflexión (R·V), garantizando lóbulos de tamaño idéntico sin duplicación.
    float currentShininess = material.shininess;
    if (hasRoughnessMap && !u_RoughnessMapsOff)
    {
        float r_perceptual = max(texture(roughnessMap, TexCoords).r, 0.05); // Mínimo estricto 0.05
        float r4 = r_perceptual * r_perceptual * r_perceptual * r_perceptual; // alpha_real^2
        currentShininess = clamp(2.0 / r4 - 2.0, 1.0, 256.0);
    }

    // Cálculo de sombra direccional
    vec3 dirLightDir = normalize(-dirLight.direction);
    float shadow = CalcShadow(FragPosLightSpace, norm, dirLightDir);

    // Acumulación de iluminación separada por fuente para que el apagón afecte solo a la red eléctrica
    vec3 daylight = CalcDirLight(dirLight, norm, viewDir, shadow, diffColor, specColor, currentShininess);
    vec3 mains = vec3(0.0);   // luminarias conectadas a la red
    if (u_NumPointLights > 0)
    {
        for (int i = 0; i < u_NumPointLights && i < MAX_POINT_LIGHTS; ++i)
        {
            mains += CalcPointLight(pointLights[i], norm, FragPos, viewDir, diffColor, specColor, currentShininess);
        }
    }
    else
    {
        mains += CalcPointLight(pointLight, norm, FragPos, viewDir, diffColor, specColor, currentShininess);
    }
    // Apagón: se corta la red eléctrica; la luz diurna interior cae (fachadas y losas la bloquean)
    vec3 result = u_Blackout ? daylight * 0.12 : daylight + mains;

    // Linterna (a batería): no la afecta el apagón
    result += CalcSpotLight(spotLight, norm, FragPos, viewDir, diffColor, specColor, currentShininess);

    // Luminarias de emergencia: puntuales, cortas (r = 7 m), mismo piso
    if (u_EmergencyLightsOn)
    {
        for (int i = 0; i < u_NumEmergencyLights && i < MAX_EMERGENCY_LIGHTS; ++i)
        {
            vec3 L = u_EmergencyLightPos[i] - FragPos;
            float d = length(L);
            if (d > 7.0 || abs(L.y) > 3.2) continue;
            float att = clamp(1.0 - pow(d / 7.0, 4.0), 0.0, 1.0) / (1.0 + 0.35 * d * d);
            result += u_EmergencyLightColor * diffColor * max(dot(norm, L / d), 0.0) * att * 2.2;
        }
    }

    // Iluminación dinámica de emergencia (estroboscópica / alarma)
    if (u_EmergencyActive)
    {
        float strobe = 0.5 + 0.5 * sin(u_Time * u_EmergencyStrobeFreq * 6.2831853);
        // Luz de alarma difusa y ambiental tintada
        vec3 emergLight = u_EmergencyColor * strobe * u_EmergencyIntensity;
        float diffEmerg = max(dot(norm, vec3(0.0, 1.0, 0.0)), 0.2);
        result += emergLight * diffColor * diffEmerg * 0.85;
    }

    // Resaltado visual interactivo si está seleccionada
    if (isSelected)
    {
        result = mix(result, vec3(1.0, 0.85, 0.25), 0.35) + vec3(0.15, 0.12, 0.03);
    }

    // Pérdida de visibilidad por humo: extinción de Beer-Lambert a lo largo del rayo de vista
    if (u_SmokeActive)
    {
        float dist = length(viewPos - FragPos);
        float sigma = 0.0;
        for (int k = 0; k < 6; ++k) sigma += smokeAt(mix(viewPos, FragPos, (float(k) + 0.5) / 6.0));
        sigma = sigma / 6.0 * u_SmokeExtinction;
        float transmittance = exp(-sigma * dist);
        vec3 smokeColor = toLinear(vec3(0.32, 0.31, 0.30)) * (u_Blackout ? 0.25 : 1.0);
        result = mix(smokeColor, result, transmittance);
    }

    // Corrección Gamma 2.2 según LearnOpenGL (Joey de Vries)
    result *= exp2(u_Exposure);
    if (u_GammaCorrection)
    {
        result = (u_ToneMap == 1) ? agxDisplay(result) : pow(result, vec3(1.0 / 2.2));
    }

    // Efecto de Viñeta Cinemática (oscurecimiento suave perimetral estilo videojuego)
    if (u_VignetteEnabled && u_Resolution.x > 0.0)
    {
        vec2 uv = gl_FragCoord.xy / u_Resolution;
        vec2 coord = (uv - 0.5) * 2.0;
        float dist = length(coord);
        float vig = clamp(1.0 - smoothstep(0.75, 1.55, dist) * 0.40, 0.0, 1.0);
        result *= vig;
    }

    FragColor = vec4(result, 1.0);
}
