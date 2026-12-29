#version 330 core

out vec4 FragColor;

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vColor;
in vec2 vTrackCoords;

struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

struct DirectionalLight {
    vec3 direction;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

struct PointLight {
    vec3 position;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float constant;
    float linear;
    float quadratic;
};

struct SpotLight {
    vec3 position;
    vec3 direction;
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float constant;
    float linear;
    float quadratic;
    float cutOff;
    float outerCutOff;
};

#define NR_DIR_LIGHTS 1
#define NR_POINT_LIGHTS 2
#define NR_SPOT_LIGHTS 2

uniform Material material;
uniform DirectionalLight dirLights[NR_DIR_LIGHTS];
uniform PointLight pointLights[NR_POINT_LIGHTS];
uniform SpotLight spotLights[NR_SPOT_LIGHTS];

uniform sampler2D diffuse_texture;
uniform vec3 viewPosition;
uniform vec3 emissive;
uniform int debugMode;

vec3 gAmbient;
vec3 gDiffuse;
vec3 gSpecular;

#define MAX_HOLES 16
uniform int holeCount;
uniform vec4 holes[MAX_HOLES];

void accumulate(vec3 lightDirection, 
                vec3 viewDirection,
                vec3 normal,
                vec3 lightAmbient,
                vec3 lightDiffuse,
                vec3 lightSpecular,
                float attenuation,
                vec3 tex) 
{
    float diffuse = max(dot(normal, lightDirection), 0.0);
    vec3 reflectDir = reflect(-lightDirection, normal);
    float spec = 0.0;
    if (diffuse > 0.0) spec = pow(max(dot(viewDirection, reflectDir), 0.0), material.shininess);

    gAmbient += attenuation * lightAmbient * material.ambient * tex;
    gDiffuse += attenuation * lightDiffuse * (diffuse * material.diffuse) * tex;
    gSpecular += attenuation * lightSpecular * (spec * material.specular);
}

void calculateSpotLight(SpotLight light, vec3 normal, vec3 viewDirection, vec3 tex) {
    vec3 toLight = light.position - vWorldPos;
    float distance = length(toLight);

    vec3 lightDirection = normalize(toLight);

    float theta = dot(lightDirection, normalize(-light.direction));
    float epsilon = light.cutOff - light.outerCutOff;
    float intensity = clamp((theta - light.outerCutOff) / epsilon, 0.0, 1.0);

    float attenuation = 1.0 / ( light.constant +
                                light.linear * distance +
                                light.quadratic * distance * distance);

    accumulate(
        lightDirection,
        viewDirection,
        normal,
        light.ambient,
        light.diffuse,
        light.specular,
        attenuation * intensity,
        tex
    );
}

void main() {
    int activeHoleCount = min(holeCount, MAX_HOLES);
    for (int i = 0; i < activeHoleCount; i++) {
        if (holes[i].w < 0.5) continue;

        float dist = length(vTrackCoords - holes[i].xy);
        if (dist < holes[i].z) discard;
    }

    gAmbient = vec3(0.0);
    gDiffuse = vec3(0.0);
    gSpecular = vec3(0.0);

    vec3 tex = texture(diffuse_texture, vUV).rgb * vColor;
    vec3 norm = normalize(vNormal);
    vec3 viewDir = normalize(viewPosition - vWorldPos);

    for (int i = 0; i < NR_DIR_LIGHTS; i++) {
        accumulate(
            normalize(-dirLights[i].direction),
            viewDir,
            norm,
            dirLights[i].ambient,
            dirLights[i].diffuse,
            dirLights[i].specular,
            1.0,
            tex
        );
    }

    for (int i = 0; i < NR_POINT_LIGHTS; i++) {
        vec3 toLight = pointLights[i].position - vWorldPos;
        float dist = length(toLight);

        float att = 1.0 / (pointLights[i].constant + 
                           pointLights[i].linear * dist +
                           pointLights[i].quadratic * dist * dist);

        accumulate(toLight / max(dist, 1e-4), viewDir, norm, pointLights[i].ambient, pointLights[i].diffuse, pointLights[i].specular, att, tex);   
    }

    for (int i = 0; i < NR_SPOT_LIGHTS; i++) {
        calculateSpotLight(spotLights[i], norm, viewDir, tex);
    }

    FragColor = vec4(gAmbient + gDiffuse + gSpecular + emissive, 1.0);
}
