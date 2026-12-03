Texture2D tCol; SamplerState tColSampler;
Texture2D tNoise; SamplerState tNoiseSampler;
Texture2D tMacro; SamplerState tMacroSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, Texture2D tCol, SamplerState tColSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tMacro, SamplerState tMacroSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D tCol, SamplerState tColSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tMacro, SamplerState tMacroSampler
#define TEXA tCol, tColSampler, tNoise, tNoiseSampler, tMacro, tMacroSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
struct SB_city {
  float2 aHw;
  float2 vHw;
  float3 vHwP;
  float hwR;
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

void initG() { aHw = (float2)0; vHw = (float2)0; vHwP = (float3)0; hwR = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.9; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float band(float u, float c, float hw) { float aa = max(fwidth(u), 1e-3); return 1.0 - smoothstep(hw - aa, hw + aa, abs(u - c)); }
float3 highway(TEXP) {
        float u = vHw.x, v = vHw.y;
        float2 p = vHwP.xz;
        float3 c = tCol.Sample(tColSampler, p / 6.0).rgb * 0.92;
        float3 m = tMacro.Sample(tMacroSampler, p / 70.0).rgb; float3 nz = tNoise.Sample(tNoiseSampler, p / 53.0).rgb;
        c *= (0.84 + 0.3 * m.r) * (0.93 + 0.14 * nz.r);
        float dist = length(vHwP - cameraPosition);
        
        float l = gmod(u - 1.20, 3.50) - 1.75;
        c *= 1.0 - 0.12 * exp(-pow((abs(l) - 0.85) / 0.3, 2.0));
        c *= lerp(1.0, 0.7, smoothstep(90.0, 700.0, dist)); 
        hwR = 0.85;
        float W = 26.40, SH = 1.20, LN = 3.50, MD = 3.00;
        float m0 = SH + 3.0 * LN, m1 = m0 + MD;
        
        if (u > m0 + 0.25 && u < m1 - 0.25) {
          float3 g = lerp(float3(0.16, 0.18, 0.1), float3(0.2, 0.18, 0.13), tNoise.Sample(tNoiseSampler, p / 7.0).g);
          hwR = 0.95; return g * (0.85 + 0.3 * nz.b);
        }
        if (u > m0 && u < m1) { hwR = 0.8; return float3(0.46, 0.45, 0.42) * (0.9 + 0.2 * nz.g); } 
        float wear = 0.75 + 0.25 * smoothstep(0.3, 0.7, tNoise.Sample(tNoiseSampler, p / 3.1).r);
        float paint = 0.0; float3 pc = float3(0.86, 0.86, 0.83);
        
        paint += band(u, SH - 0.1, 0.075) + band(u, W - SH + 0.1, 0.075);
        
        float dash = step(gmod(v, 12.0), 3.0);
        for (int j = 1; j < 3; j++) { paint += dash * (band(u, SH + float(j) * LN, 0.06) + band(u, m1 + float(j) * LN, 0.06)); }
        paint = clamp(paint, 0.0, 1.0);
        
        float yl = band(u, m0 - 0.2, 0.055) + band(u, m1 + 0.2, 0.055);
        c = lerp(c, pc * 0.85, paint * wear * 0.85);
        c = lerp(c, float3(0.72, 0.55, 0.16) * 0.85, clamp(yl, 0.0, 1.0) * wear * 0.85);
        hwR = lerp(0.9, 0.6, paint);
        
        c *= 1.0 - 0.2 * (1.0 - smoothstep(0.0, 0.6, u)) - 0.2 * (1.0 - smoothstep(0.0, 0.6, W - u));
        return c;
      }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vHw = aHw; vHwP = (float4(transformed, 1.0)).xyz;


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	diffuseColor.rgb = highway(TEXA);

	

	

	

	

	roughnessFactor = hwR;

	metalnessFactor = metalness;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	

	

	

	

	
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
G.aHw = float2(U1.x, U1.y);
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tCol, tColSampler, tNoise, tNoiseSampler, tMacro, tMacroSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tCol, tColSampler, tNoise, tNoiseSampler, tMacro, tMacroSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
