Texture2D tWN; SamplerState tWNSampler;
Texture2D tWNoise; SamplerState tWNoiseSampler;
Texture2D tRefl; SamplerState tReflSampler;
Texture2D tShore; SamplerState tShoreSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, Texture2D tWN, SamplerState tWNSampler, Texture2D tWNoise, SamplerState tWNoiseSampler, Texture2D tRefl, SamplerState tReflSampler, Texture2D tShore, SamplerState tShoreSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D tWN, SamplerState tWNSampler, Texture2D tWNoise, SamplerState tWNoiseSampler, Texture2D tRefl, SamplerState tReflSampler, Texture2D tShore, SamplerState tShoreSampler
#define TEXA tWN, tWNSampler, tWNoise, tWNoiseSampler, tRefl, tReflSampler, tShore, tShoreSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define NO_SSR 
#define HAS_SHORE 
struct SB_city {
  float3 vWPw;
  float4x4 uTexMat;
  float4 vRefl;
  float uWTime;
  float uReflOn;
  float4 uShoreBox;
  float3 wN;
  float wR;
  float wDist;
  float wSh;
  float2 wDisp;
  float wSlick;
  float wShore;
  float wNearS;
  float wStreak;
  float3 WPOS;
  float3 WN;
  float2 UV0;
  float4 VC;
  float3 cameraPosition;
  float2 vUv;
  float2 vMapUv;
  float2 vEmissiveMapUv;
  float2 vRoughnessMapUv;
  float2 vMetalnessMapUv;
  float2 vAlphaMapUv;
  float4 vColor;
  float3 vNormal;
  float3 vViewPosition;
  float4 fragCoord;
  float3 diffuse;
  float opacity;
  float roughness;
  float metalness;
  float3 emissive;
  float4 diffuseColor;
  float roughnessFactor;
  float metalnessFactor;
  float3 normal;
  float3 totalEmissiveRadiance;
  float _discard;

float gmod(float x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float2 y) { return x - y * floor(x / y); }
float3 gmod(float3 x, float y) { return x - y * floor(x / y); }
float3 gmod(float3 x, float3 y) { return x - y * floor(x / y); }
float4 gmod(float4 x, float y) { return x - y * floor(x / y); }
float pow2(float x) { return x * x; }
float3 pow2(float3 x) { return x * x; }
float pow3(float x) { return x * x * x; }
float pow4(float x) { float x2 = x * x; return x2 * x2; }
float max3(float3 v) { return max(max(v.x, v.y), v.z); }
float average(float3 v) { return dot(v, float3(0.3333333, 0.3333333, 0.3333333)); }
float luminance(float3 rgb) { return dot(rgb, float3(0.2126729, 0.7151522, 0.0721750)); }
float rand(float2 uv) { float a = 12.9898, b = 78.233, c = 43758.5453; float dt = dot(uv.xy, float2(a, b)), sn = dt - 3.14159265 * floor(dt / 3.14159265); return frac(sin(sn) * c); }
float3 transformDirection(float3 d, float m) { return normalize(d); }
float3 inverseTransformDirection(float3 d, float m) { return normalize(d); }

void initG() { vWPw = (float3)0; uTexMat = (float4x4)0; vRefl = (float4)0; uWTime = (float)0; uReflOn = (float)0; uShoreBox = (float4)0; wN = (float3)0; wR = (float)0; wDist = (float)0; wSh = (float)0; wDisp = (float2)0; wSlick = (float)0; wShore = (float)0; wNearS = (float)0; wStreak = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; uTexMat = float4x4(1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0); uWTime = 0.0; uReflOn = 0.0; uShoreBox = float4(-6400.0, -8000.0, 12800.0, 17600.0); wSh = 1.0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.06; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float2 wn(float2 uv, TEXP) { return tWN.Sample(tWNSampler, uv).rg * 2.0 - 1.0; }
float3 river(TEXP) {
        float2 p = vWPw.xz;
        float dist = length(vWPw - cameraPosition); wDist = dist;
        float t = uWTime;
        
        float3 m1 = tWNoise.Sample(tWNoiseSampler, p / 900.0 + float2(0.0, t * 0.0015)).rgb;
        float3 m2 = tWNoise.Sample(tWNoiseSampler, float2(p.x / 260.0, p.y / 1400.0) + float2(0.31, t * 0.004)).rgb;
        float slick = smoothstep(0.52, 0.72, m1.g) * 0.8 + smoothstep(0.62, 0.8, m2.r) * 0.35;
        
        wShore = 400.0;
          wShore = tShore.Sample(tShoreSampler, (p - uShoreBox.xy) / uShoreBox.zw).r * 400.0;
        float nearS = 1.0 - smoothstep(6.0, 70.0, wShore);
        
        float3 m3 = tWNoise.Sample(tWNoiseSampler, p / 520.0 + float2(t * 0.003, -t * 0.002)).rgb;
        float gust = smoothstep(0.45, 0.75, m3.b) * (1.0 - slick);
        slick = clamp(slick + nearS * 0.35, 0.0, 1.0); wSlick = slick; wNearS = nearS;
        
        
        float s1 = tWNoise.Sample(tWNoiseSampler, float2(p.x / 34.0, p.y / 520.0) + float2(t * 0.0008, t * 0.003)).g;
        float s2 = tWNoise.Sample(tWNoiseSampler, float2(p.x / 11.0 + p.y / 900.0, p.y / 260.0) + float2(0.57, t * 0.005)).r;
        float streak = smoothstep(0.58, 0.8, s1) * 0.7 + smoothstep(0.66, 0.86, s2) * 0.45;
        streak *= (1.0 - 0.7 * nearS); wStreak = streak;
        
        
        
        float2 pr1 = mul(p, float2x2(0.829, -0.559, 0.559, 0.829)), pr2 = mul(p, float2x2(0.438, 0.899, -0.899, 0.438));
        float amp = 0.55 + 0.9 * m3.g;
        float2 n = wn(p / 9.0 + float2(t * 0.021, t * 0.013), TEXA) * 0.55
               + wn(float2(-p.y, p.x) / 14.0 + float2(t * -0.012, t * 0.017), TEXA) * 0.45
               + wn(pr1 / 53.0 + float2(t * 0.004, -t * 0.006), TEXA) * 0.7 * amp
               + wn(pr2 / 173.0 + float2(-t * 0.002, t * 0.003), TEXA) * 0.5 * (1.5 - amp * 0.7);
        float fade = lerp(1.0, 0.45, smoothstep(60.0, 2500.0, dist));
        n *= 0.34 * fade * (1.0 - 0.55 * slick) * (1.0 + 0.8 * gust + 0.6 * streak);
        
        
        n += (wn(float2(p.x / 380.0, p.y / 170.0) + float2(t * 0.0012, -t * 0.002), TEXA) * 0.7 + wn(p / 95.0 + float2(-t * 0.003, t * 0.002), TEXA) * 0.45)
             * 0.15 * smoothstep(300.0, 1800.0, dist) * (1.0 - 0.5 * slick);
        wN = normalize(float3(n.x, 1.0, n.y));
        
        
        float2 rip = wn(float2(p.x / 26.0, p.y / 7.0) + float2(t * 0.011, -t * 0.019), TEXA) + 0.6 * wn(p / 61.0 + float2(-t * 0.006, t * 0.009), TEXA);
        wDisp = n * (0.9 - 0.5 * slick) + rip * 0.09 * (1.0 - 0.5 * slick);
        
        
        wR = clamp(0.09 + 0.08 * (1.0 - slick) + 0.1 * gust + 0.07 * streak + 0.07 * smoothstep(300.0, 5000.0, dist), 0.07, 0.32);
        
        wR = clamp(wR + (tWNoise.Sample(tWNoiseSampler, p / 1500.0 + float2(0.13, t * 0.0006)).g - 0.5) * 0.22 * smoothstep(400.0, 1500.0, dist), 0.06, 0.34);
          wR = max(wR + 0.05, 0.13); 
        
        
        float3 c = float3(0.0600, 0.0820, 0.0900);
        c *= 0.85 + 0.3 * m1.r;
        c = lerp(c, float3(0.07, 0.085, 0.075), smoothstep(0.4, 0.8, m2.b) * 0.5);
        c = lerp(c, float3(0.06, 0.066, 0.055), nearS * 0.55);
        c = lerp(c, c * float3(0.8, 0.9, 1.05), smoothstep(150.0, 400.0, wShore));
        c *= 1.0 + 0.25 * streak;
        
        
        {
          float fn = tWNoise.Sample(tWNoiseSampler, p / 23.0 + float2(t * 0.002, -t * 0.003)).g, fn2 = tWNoise.Sample(tWNoiseSampler, p / 6.0 + float2(-t * 0.004, t * 0.002)).b;
          float wash = (1.0 - smoothstep(1.0, 9.0 + 6.0 * fn, wShore)) * smoothstep(0.35, 0.65, fn * 0.6 + fn2 * 0.6);
          c = lerp(c, float3(0.2, 0.205, 0.19), wash * 0.55);
          float silt = (1.0 - smoothstep(10.0, 120.0, wShore)) * (0.55 + 0.45 * fn);
          c = lerp(c, float3(0.085, 0.08, 0.058), silt * 0.4);
        }
        return c;
      }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
        vWPw = (float4(transformed, 1.0)).xyz; vRefl = mul(float4(vWPw, 1.0), uTexMat);


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	diffuseColor.rgb = river(TEXA);

	

	

	

	

	roughnessFactor = wR;

	metalnessFactor = metalness;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	normal = normalize((float4(wN, 0.0)).xyz);

	

	

	

	
 return diffuseColor.rgb;
}
};

float3 t_wp = float3(WP.x, WP.z, WP.y) / 100.0;
float3 t_cp = float3(CP.x, CP.z, CP.y) / 100.0;
float3 t_n = normalize(float3(N.x, N.z, N.y));
SB_city G;
G.initG();
G.WPOS = t_wp; G.WN = t_n; G.UV0 = UV0; G.VC = VC; G.cameraPosition = t_cp;
G.vUv = UV0; G.vMapUv = UV0; G.vEmissiveMapUv = UV0; G.vRoughnessMapUv = UV0; G.vMetalnessMapUv = UV0; G.vAlphaMapUv = UV0; G.vColor = VC; G.vNormal = t_n; G.vViewPosition = t_cp - t_wp;

G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, tWN, tWNSampler, tWNoise, tWNoiseSampler, tRefl, tReflSampler, tShore, tShoreSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, tWN, tWNSampler, tWNoise, tWNoiseSampler, tRefl, tReflSampler, tShore, tShoreSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
