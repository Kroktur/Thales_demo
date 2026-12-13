// https://www.geeks3d.com/20091009/shader-library-night-vision-post-processing-filter-glsl/
struct PushConstants
{
    float time;
    float gainVal;
    float aspect;
    uint mode;
};


[[vk::push_constant]]
ConstantBuffer<PushConstants> pc;


[[vk::binding(0, 0)]]
Sampler2D sampleScene;

struct VSOutput
{
    float2 uv  : TEXCOORD0;
    float4 pos : SV_Position;
};

[shader("vertex")]
VSOutput vertMain(uint vid: SV_VulkanVertexID)
{
    VSOutput o;
    o.uv  = float2(float((vid << 1) & 2), float(vid & 2));
    o.pos = float4(o.uv * 2.0 - 1.0, 0.0, 1.0);
    return o;
}


float hash(float2 p)
{
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float3 tonemapACES(float3 x)
{
    return x;
}

// THERMAL

static const int paletteCount = 10;

static const float3 colors[paletteCount] = {
    float3(0.00, 0.00, 0.04), // noir bleuté (froid)
    float3(0.13, 0.00, 0.35), // indigo
    float3(0.34, 0.00, 0.58), // violet
    float3(0.58, 0.02, 0.59), // magenta
    float3(0.77, 0.13, 0.42), // rose rouge
    float3(0.90, 0.28, 0.15), // rouge orangé
    float3(0.97, 0.47, 0.01), // orange
    float3(1.00, 0.68, 0.00), // ambre
    float3(1.00, 0.87, 0.24), // jaune
    float3(1.00, 1.00, 0.95)  // blanc (chaud)
};

float3 ThermalPalette(float t)
{
    float clamp = (t < 0 ? 0 : t > 1 ? 1 : t) * paletteCount;
    int intClamp = min(int(clamp), paletteCount - 2);
    return lerp(colors[intClamp], colors[intClamp + 1], clamp - float(intClamp));
}

static const float PI = 3.14159265359;
static float BLUR_RADIUS = 1.5;

static const float SIGMA = 0.8;
float SGaussian(float dx,float dy)
{
    return 1 / (2 * PI * SIGMA * SIGMA) * exp(-((dx * dx + dy * dy) / (2 * SIGMA * SIGMA)));
}

float3 GaussianBlur(float2 uv)
{
    uint width, height;
    sampleScene.GetDimensions(width, height);
    float2 texel = BLUR_RADIUS / float2(width, height);

    float3 sum = float3(0.0, 0.0, 0.0);
    float total = 0.0;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            float weight = SGaussian(x, y);
            sum += sampleScene.SampleLevel(uv + float2(x, y) * texel, 0).rgb * weight;
            total += weight;
        }
    }
    return sum / total;
}


float ScopeMask(float2 uv)
{
    float2 p = (uv - 0.5) * float2(pc.aspect, 1.0); 
    return 1.0 - smoothstep(0.45, 0.55, length(p));
}

static const float luminanceThreshold = 0.2; // 0.2
static const float colorAmplification = 0.4; // 4.0
static const float effectCoverage = 1.0;     // 0.5


static const float NIGHT_GAIN = 60.0;
static const float NIGHT_NOISE = 0.05;
[shader("fragment")]
float4 fragMain(float2 uv : TEXCOORD0) : SV_Target
{
    float3 col = sampleScene.Sample(uv).rgb;
    //none 
    if (pc.mode == 0)
    {
        return float4(tonemapACES(col), 1.0);
    }
    //thermal
    if (pc.mode == 2)
    {
        float4 thermal = float4(ThermalPalette(GaussianBlur(uv).r).rgb,1);
        //thermal.rbg *= ScopeMask(uv);
        return thermal;
    }

    col = GaussianBlur(uv);
    //lumiance color to one float
    float lum = dot(col, float3(0.2126, 0.7152, 0.0722));
    lum *= 100;
    // exponential tone mapping
    lum = 1.0 - exp(-lum);

    float3 phosphor = float3(0.75, 0.90, 1.0);
    float3 result = phosphor * lum;

    return float4(result, 1.0);
}
