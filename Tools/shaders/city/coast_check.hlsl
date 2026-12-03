Texture2D tAtlas; SamplerState tAtlasSampler;
Texture2D tNoise; SamplerState tNoiseSampler;
Texture2D tPave; SamplerState tPaveSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, Texture2D tAtlas, SamplerState tAtlasSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tPave, SamplerState tPaveSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D tAtlas, SamplerState tAtlasSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tPave, SamplerState tPaveSampler
#define TEXA tAtlas, tAtlasSampler, tNoise, tNoiseSampler, tPave, tPaveSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
#define USE_COLOR
struct SB_city {
  float aTile;
  float vTile;
  float2 vCuv;
  float3 vCwp;
  float vCny;
  float cR;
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

void initG() { aTile = (float)0; vTile = (float)0; vCuv = (float2)0; vCwp = (float3)0; vCny = (float)0; cR = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.88; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float3 atlasTile(float t, float2 q, TEXP) {
        float2 off = float2(gmod(t, 2.0) * 0.5, 0.5 - floor(t / 2.0) * 0.5);
        return tAtlas.SampleGrad(tAtlasSampler, off + 0.002 + frac(q) * 0.496, ddx(q) * 0.496, ddy(q) * 0.496).rgb;
      }
float3 coast(TEXP) {
        float t = floor(vTile + 0.5);
        float3 p = vCwp; cR = 0.9;
        float3 nz = tNoise.Sample(tNoiseSampler, p.xz / 47.0 + p.y * 0.01).rgb;
        float3 c = (float3)0;
        if (t < 3.5) {
          c = atlasTile(t, vCuv, TEXA);
          c = pow(c, ((float3)(0.92))) * 1.05;
          
          float sk = tNoise.Sample(tNoiseSampler, float2(vCuv.x * 0.37 + p.x * 0.003, 0.2 + p.y * 0.006)).r;
          c *= 1.0 - 0.28 * smoothstep(0.55, 0.85, sk) * (1.0 - abs(vCny));
          c *= 0.86 + 0.28 * nz.g;
        } else if (t < 4.5) { c = ((float3)(1.0)); cR = 0.55; }
        else if (t < 5.5) { 
          float n2 = tNoise.Sample(tNoiseSampler, p.xz / 9.0).g;
          c = lerp(float3(0.085, 0.115, 0.045), float3(0.14, 0.15, 0.065), n2) * (0.85 + 0.3 * nz.r);
          c *= 0.94 + 0.06 * step(0.5, frac(p.x / 3.0 + p.z / 7.0));
          cR = 0.95;
        } else if (t < 6.5) { 
          c = tPave.Sample(tPaveSampler, p.xz / 6.0).rgb;
          float2 hp = p.xz / float2(0.9, 0.78);
          float row = floor(hp.y), cu = frac(hp.x + 0.5 * gmod(row, 2.0)), cv = frac(hp.y);
          float jn = 1.0 - smoothstep(0.0, 0.07, min(min(cu, 1.0 - cu), min(cv, 1.0 - cv)));
          float fwp = clamp(fwidth(hp.x) * 2.0, 0.0, 1.0);
          c *= float3(0.8, 0.77, 0.73) * (1.0 - 0.2 * jn * (1.0 - fwp)) * (0.9 + 0.2 * nz.r);
          cR = 0.86;
        } else if (t > 7.5) { 
          float q = t < 8.5 ? vCuv.x / 0.3 : vCuv.y / 0.12, f = frac(q), aa = clamp(fwidth(q), 0.0, 1.0);
          float rib = lerp(0.82 + 0.3 * smoothstep(0.35, 0.5, f) * (1.0 - smoothstep(0.5, 0.65, f)), 1.0, aa);
          c = ((float3)(rib)) * (0.85 + 0.25 * nz.r) * (1.0 - 0.25 * smoothstep(0.6, 0.9, tNoise.Sample(tNoiseSampler, p.xz / 9.0 + p.y * 0.05).g)); cR = 0.6;
        } else { 
          float f = frac(vCuv.x / 0.115), aa = fwidth(vCuv.x / 0.115);
          if (aa < 0.35 && abs(f - 0.5) > 0.09 + aa) { _discard = 1.0; return float3(0, 0, 0); }
          c = ((float3)(1.0)); cR = 0.55;
        }
        
        float yw = p.y - -1.60;
        float wetTop = 0.75 + 0.45 * nz.b;
        float wet = 1.0 - smoothstep(wetTop - 0.35, wetTop, yw);
        c = lerp(c, c * float3(0.42, 0.47, 0.36), wet * 0.85);
        c *= lerp(1.0, 0.45, 1.0 - smoothstep(-0.6, 0.05, yw));
        cR = lerp(cR, 0.35, wet * 0.8);
        c *= lerp(1.0, 0.82, smoothstep(250.0, 1100.0, length(p - cameraPosition)));
        return c;
      }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vTile = aTile; vCuv = uv; vCwp = (float4(transformed, 1.0)).xyz; vCny = normal.y;


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	diffuseColor.rgb = coast(TEXA);

	diffuseColor *= vColor;

	

	

	

	roughnessFactor = cR;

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
G.aTile = U1.x;
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tAtlas, tAtlasSampler, tNoise, tNoiseSampler, tPave, tPaveSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tAtlas, tAtlasSampler, tNoise, tNoiseSampler, tPave, tPaveSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
