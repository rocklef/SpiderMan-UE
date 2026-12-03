Texture2D map; SamplerState mapSampler;
Texture2D roughnessMap; SamplerState roughnessMapSampler;
Texture2D tMacro; SamplerState tMacroSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, Texture2D map, SamplerState mapSampler, Texture2D roughnessMap, SamplerState roughnessMapSampler, Texture2D tMacro, SamplerState tMacroSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D map, SamplerState mapSampler, Texture2D roughnessMap, SamplerState roughnessMapSampler, Texture2D tMacro, SamplerState tMacroSampler
#define TEXA map, mapSampler, roughnessMap, roughnessMapSampler, tMacro, tMacroSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
#define USE_MAP
struct SB_city {
  float4 uCirc[24];
  float uEdgeX;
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

void initG() { for (int zi_uCirc = 0; zi_uCirc < 24; zi_uCirc++) uCirc[zi_uCirc] = (float4)0; uEdgeX = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; uCirc[0] = float4(-29.200831298163823, -183.05180806816546, 4.299275371432305, 3.0); uCirc[1] = float4(-23.268982380464312, -202.4942237811498, 3.332107127970085, 1.0); uCirc[2] = float4(-34.930957808936924, -174.91187667079348, 2.725107964500785, 3.0); uCirc[3] = float4(-24.53778126196165, -192.68256434257876, 3.223540659295395, 1.0); uCirc[4] = float4(23.387407989683588, -192.94747188928022, 4.114263264136389, 1.0); uCirc[5] = float4(22.8550861307599, -218.29027705998715, 4.127482249448076, 1.0); uCirc[6] = float4(36.44152861334417, -177.02170215854179, 2.4621427599340677, 1.0); uCirc[7] = float4(35.137005519188435, -206.03762379860362, 3.3472376947756857, 1.0); uCirc[8] = float4(-22.10817193151752, -105.08843026206962, 2.229886260489002, 2.0); uCirc[9] = float4(-28.801198575813125, -125.20921045071839, 2.6105075080879034, 0.0); uCirc[10] = float4(-24.234008657049117, -137.49955844502756, 3.632025030441582, 0.0); uCirc[11] = float4(-32.17393988460296, -112.55316139375557, 3.21384545234032, 0.0); uCirc[12] = float4(23.963704306274103, -113.10589468403143, 2.8875806845258922, 2.0); uCirc[13] = float4(34.83551034036818, -102.5851881689187, 3.1384528933558613, 0.0); uCirc[14] = float4(25.060458295977035, -140.99934446570492, 3.258937177527696, 3.0); uCirc[15] = float4(24.378700599306704, -129.37866768389483, 2.2288042820058767, 1.0); uCirc[16] = float4(0.0, 0.0, -1.0, 0.0); uCirc[17] = float4(0.0, 0.0, -1.0, 0.0); uCirc[18] = float4(0.0, 0.0, -1.0, 0.0); uCirc[19] = float4(0.0, 0.0, -1.0, 0.0); uCirc[20] = float4(0.0, 0.0, -1.0, 0.0); uCirc[21] = float4(0.0, 0.0, -1.0, 0.0); uCirc[22] = float4(0.0, 0.0, -1.0, 0.0); uCirc[23] = float4(0.0, 0.0, -1.0, 0.0); uEdgeX = 44.0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 1.0; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	diffuseColor *= map.Sample(mapSampler, vMapUv);
      { float2 wp = float2(vMapUv.x, -vMapUv.y) * 9.6;
        
        
        float h1 = tMacro.Sample(tMacroSampler, wp * 0.0071 + 0.53).b, h2 = tMacro.Sample(tMacroSampler, wp * 0.021 + 0.21).r;
        diffuseColor.rgb *= lerp(float3(1.07, 0.97, 0.9), float3(0.9, 0.96, 1.05), smoothstep(0.3, 0.72, h1));
        float path = smoothstep(0.55, 0.8, h2) * (0.6 + 0.4 * tMacro.Sample(tMacroSampler, wp * 0.13).g);
        diffuseColor.rgb = lerp(diffuseColor.rgb, diffuseColor.rgb * 1.22 + float3(0.012, 0.011, 0.01), path * 0.7);
        float ex = abs(wp.x);
        diffuseColor.rgb *= 1.0 - 0.3 * smoothstep(uEdgeX - 4.0, uEdgeX - 0.5, ex) * (0.6 + 0.4 * h2);
        
        float lum = dot(diffuseColor.rgb, float3(0.3, 0.59, 0.11));
        for (int i = 0; i < 24; i++) {
          float4 C = uCirc[i]; if (C.z < 0.0) continue;
          float d = length(wp - C.xy) - C.z;
          if (d > 0.05) continue;
          float m = 1.0 - smoothstep(-0.04, 0.03, d);
          float rim = (1.0 - smoothstep(-0.34, -0.3, d)) * smoothstep(-0.46, -0.42, d); 
          float3 pc = C.w < 0.5 ? float3(0.07, 0.2, 0.3) : C.w < 1.5 ? float3(0.09, 0.22, 0.24) : C.w < 2.5 ? float3(0.16, 0.17, 0.2) : float3(0.06, 0.12, 0.26);
          float wr = tMacro.Sample(tMacroSampler, wp * 0.31 + C.xy * 0.01).g * 0.6 + tMacro.Sample(tMacroSampler, wp * 1.9).r * 0.5;
          float keep = smoothstep(0.34, 0.62, wr);
          float3 painted = pc * clamp(lum / 0.16, 0.45, 1.5);
          painted = lerp(painted, float3(0.5, 0.52, 0.52) * clamp(lum / 0.16, 0.45, 1.5), rim * 0.8);
          diffuseColor.rgb = lerp(diffuseColor.rgb, painted, m * keep * 0.5); 
        } }
      { float a = tMacro.Sample(tMacroSampler, vMapUv * 0.061).r, b = tMacro.Sample(tMacroSampler, vMapUv * 0.23 + 0.37).g, c = tMacro.Sample(tMacroSampler, vMapUv * 0.9 + 0.11).b;
        diffuseColor.rgb *= 0.74 + 0.42 * a * (0.7 + 0.6 * b);
        diffuseColor.rgb = lerp(diffuseColor.rgb, ((float3)(dot(diffuseColor.rgb, ((float3)(0.33))))), 0.12 + 0.25 * smoothstep(0.55, 0.8, c));
        diffuseColor.rgb *= lerp(1.0, roughnessMap.Sample(roughnessMapSampler, vRoughnessMapUv).r, 0.8);
        diffuseColor.rgb = diffuseColor.rgb * 1.2 + float3(0.014, 0.012, 0.011); 
        
        diffuseColor.rgb = lerp(diffuseColor.rgb, ((float3)(dot(diffuseColor.rgb, float3(0.3, 0.59, 0.11)))), 0.2);
        diffuseColor.rgb *= 1.0 - 0.18 * smoothstep(0.5, 0.2, a) * (0.5 + 0.5 * b); }

	

	

	

	

	roughnessFactor = roughness; roughnessFactor *= roughnessMap.Sample(roughnessMapSampler, vUv).g;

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

G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, map, mapSampler, roughnessMap, roughnessMapSampler, tMacro, tMacroSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, map, mapSampler, roughnessMap, roughnessMapSampler, tMacro, tMacroSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
