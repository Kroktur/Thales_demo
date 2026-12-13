struct VSInput {
    float3 inPosition;
    float3 normal;
    float4 inColor;
    float2 inTexCoord;
    float4 Tangeant;
};

struct UniformBuffer {
    float4x4 view;
    float4x4 proj;
    float4x4 invView;
};
[[vk::binding(0, 0)]]
ConstantBuffer<UniformBuffer> ubo;

static float MIN_TEMP = -20;
static float MAX_TEMP = 200;

struct VSOutput
{
    float4 pos : SV_Position;
    float3 normal;
    float3 worldSpacePos;
    float3 eyePos;
    float2 fragTexCoord;
    float4 fragColor;
    float3 tangent;
    float3 bitangent;
};

struct PushData
{
    float4x4 model;
    int lightCount;
    float emissiveFactor;
    float temp;
    int activeTemp;
};

[[vk::push_constant]] ConstantBuffer<PushData> pc;

[shader("vertex")]
VSOutput vertMain(VSInput input) {
    VSOutput output;
    float4 worldPos = mul(pc.model, float4(input.inPosition, 1.0));
    output.pos = mul(ubo.proj, mul(ubo.view, worldPos));
    output.worldSpacePos = worldPos.xyz;
    float4 eyePos = mul(ubo.invView, float4(0.0, 0.0, 0.0, 1.0));
    output.eyePos = eyePos.xyz;
    output.fragTexCoord = input.inTexCoord;
    output.fragColor = input.inColor;
    output.normal = normalize(mul(pc.model, float4(input.normal.xyz, 0.0))).xyz;
    output.tangent = normalize(mul(pc.model, float4(input.Tangeant.xyz, 0.0))).xyz;
    float3 bitangent = cross(output.normal, output.tangent) * input.Tangeant.w;
    output.bitangent = normalize(bitangent);
    return output;
}

struct LightData
{
    float3 pos;
    float intensity;
    float3 dir;
    float openAngle;
    float3 color;
    float AddSmooth;
    float3 specColor;
    int lightType;
}

[[vk::binding(0, 1)]]
StructuredBuffer<LightData> lights;

[[vk::binding(0, 2)]]
Sampler2D albedoTexture;
[[vk::binding(0, 3)]]
Sampler2D normalTexture;
[[vk::binding(0, 4)]]
Sampler2D ormTexture;
[[vk::binding(0, 5)]]
Sampler2D emissiveTexture;

static const float3 ambiantLight = float3(0.02, 0.02, 0.02);
// TODO make it push constant2
static const bool disneyDiffuse = false;
static const float PI = 3.14159265359;
static const float FLOAT_MAX = 3.402823466e+38F;
static const float EPSILON = 1e-5f;

float3 ComputeF0(float3 albedo, float metallic) {
    return lerp(float3(0.04, 0.04, 0.04), albedo, metallic);
}

float3 FresnelSchlick(float3 F0, float VDotH) {
    return F0 + (float3(1.0, 1.0, 1.0) - F0) * pow(1.0 - VDotH, 5.0);
}

float DistributionGGX(float NDotH,float a2) {
    float denom = (NDotH * NDotH) * (a2 - 1.0) + 1.0;
    return a2 / (PI * denom * denom);
}

float GeometrySchlickGGX(float NDotX, float k) {
    return NDotX / (NDotX * (1.0 - k) + k);
}

float3 LambertDiffuse(float3 albedo) {
    return albedo / PI;
}

float FD90(float roughness, float VDotH) {
   return 0.5 + 2.0 * VDotH * VDotH * roughness;
}

float3 DisneyDiffuse(float3 albedo, float fd90, float NDotL, float NDotV) {
    float o1 = 1.0 + (fd90 - 1.0) * pow(1.0 - NDotL, 5.0);
    float o2 = 1.0 + (fd90 - 1.0) * pow(1.0 - NDotV, 5.0);
    return albedo * o1 * o2 / PI;
}

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET {

    if (pc.activeTemp != 0)
    {
        float clampT = clamp(pc.temp, MIN_TEMP, MAX_TEMP);
        return float4((clampT - MIN_TEMP) / (MAX_TEMP - MIN_TEMP), 0, 0, 1.0f);
    }

    float4 albedoMap = albedoTexture.Sample(vertIn.fragTexCoord).xyzw;
    float3 normalMap = normalTexture.Sample(vertIn.fragTexCoord).xyz * 2.0 - float3(1.0,1.0,1.0);
    float3 ormMap = ormTexture.Sample(vertIn.fragTexCoord).xyz;
    float3 emissiveMap = emissiveTexture.Sample(vertIn.fragTexCoord).xyz;

    float occlusion = ormMap.r;
    float roughness = ormMap.g;
    float metallic = ormMap.b;

    float3 albedo = albedoMap.xyz;
    float3x3 TBN = transpose(float3x3(vertIn.tangent, vertIn.bitangent, vertIn.normal));
    float3 normal = normalize(mul(TBN, normalMap));
    float3 result = albedo * (1 - metallic) * ambiantLight * occlusion;
    float3 V = normalize(vertIn.eyePos - vertIn.worldSpacePos);

    const float a = max(roughness * roughness, 0.001);
    const float a2 = a * a;
    const float k = pow(roughness + 1.0, 2.0) / 8.0;
    const float3 F0 = ComputeF0(albedo, metallic);

    float3 diff = float3(0.0, 0.0, 0.0);
    if(!disneyDiffuse) 
    {
        diff = LambertDiffuse(albedo);
    }

    for (int i = 0; i < pc.lightCount; ++i)
    {

        LightData currentLight = lights[i];
        float rSqr = FLOAT_MAX;
        float3 L = float3(0.0, 0.0, 0.0);

        // point Light
        if (currentLight.lightType == 0)
        {
            float3 dir = currentLight.pos - vertIn.worldSpacePos;
            rSqr = dot(dir, dir);
            L = normalize(dir);
        }
        // dir light
        else if (currentLight.lightType == 1)
        {
            L = normalize(-currentLight.dir);
        }
        // spot light
        else if (currentLight.lightType == 2)
        {
           float3 dir = currentLight.pos - vertIn.worldSpacePos;
            rSqr = dot(dir, dir);
            L = normalize(dir);
        }
        else
        {
            continue;
        }

       // if(rSqr < EPSILON)
       //     continue;

        float NDotL = max(dot(normal, L), 0.0);
        float NDotV = max(dot(normal, V), 0.0);

        //if(NDotL < EPSILON || NDotV < EPSILON)
        //    continue;

        float3 H = normalize(L + V);
        float VDotH = max(dot(V, H), 0.0);
        float NDotH = max(dot(normal, H), 0.0);

        float3 F = FresnelSchlick(F0, VDotH);
        float D = DistributionGGX(NDotH, a2);
        float G = GeometrySchlickGGX(NDotL, k) * GeometrySchlickGGX(NDotV, k);

        float3 kd = (float3(1.0, 1.0, 1.0) - F) * (1.0 - metallic);
        float3 spec = (D * F * G) / (4.0 * NDotL * NDotV);
        spec *= currentLight.specColor.xyz;

        if(disneyDiffuse)
        {
            float fd90 = FD90(roughness, VDotH);
            diff = DisneyDiffuse(albedo, fd90, NDotL, NDotV);
        }

        float E = 0.0f;
        // point light
        if (currentLight.lightType == 0)
        {
            E = currentLight.intensity / (4.0 * PI * rSqr);
        }
        // dir light
        else if (currentLight.lightType == 1)
        {
            E = currentLight.intensity;
        }
        // spot light
        else
        {
            float spotAngle = dot(normalize(-currentLight.dir), L);
            float cosInner = cos(currentLight.openAngle);
            float cosOuter = cos(currentLight.openAngle + currentLight.AddSmooth);
            float spotAttenuation = smoothstep(cosOuter, cosInner, spotAngle);
            float attenuation = currentLight.intensity / (4.0 * PI * rSqr);
            E = attenuation * spotAttenuation;
        }

        result += (kd * diff + spec) * currentLight.color.xyz * NDotL * E;
    }

    result += emissiveMap * pc.emissiveFactor;
    result = result / (result + float3(1.0, 1.0, 1.0));

   return float4(result.xyz,1.0);
}