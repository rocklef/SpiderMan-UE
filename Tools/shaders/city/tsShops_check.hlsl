Texture2D map; SamplerState mapSampler;
Texture2D emissiveMap; SamplerState emissiveMapSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, float2 U2, float2 U3, float2 U4, Texture2D map, SamplerState mapSampler, Texture2D emissiveMap, SamplerState emissiveMapSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D map, SamplerState mapSampler, Texture2D emissiveMap, SamplerState emissiveMapSampler
#define TEXA map, mapSampler, emissiveMap, emissiveMapSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
#define USE_COLOR
#define USE_MAP
struct SB_city {
  float3 aTan;
  float4 aRoom;
  float3 vTanW;
  float4 vRoom;
  float3 vWP;
  float3 vNW;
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

void initG() { aTan = (float3)0; aRoom = (float4)0; vTanW = (float3)0; vRoom = (float4)0; vWP = (float3)0; vNW = (float3)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; diffuse = float3(0.02955683443236377, 0.02955683443236377, 0.02955683443236377); opacity = 1.0; roughness = 0.05; metalness = 0.0; emissive = float3(1.0, 1.0, 1.0); fragCoord = float4(0, 0, 0.5, 1); }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );
 vTanW = aTan; vRoom = aRoom; vNW = normal; vWP = (float4(transformed, 1.0)).xyz;

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	diffuseColor *= map.Sample(mapSampler, vMapUv);
 diffuseColor.rgb = ((float3)(0.03));

	diffuseColor *= vColor;

	

	

	

	roughnessFactor = roughness;

	metalnessFactor = metalness;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	

	

	

	{
          float3 V = normalize(vWP - cameraPosition), Nn = normalize(vNW), Tt = normalize(vTanW);
          float dx = dot(V, Tt), dy = V.y, dz = max(-dot(V, Nn), 1e-3);
          float2 sz = vRoom.zw, p = vRoom.xy * sz; const float D = 5.5;
          float tx = dx > 1e-4 ? (sz.x - p.x) / dx : (dx < -1e-4 ? -p.x / dx : 1e5);
          float ty = dy > 1e-4 ? (sz.y + 0.6 - p.y) / dy : (dy < -1e-4 ? -(p.y + 0.5) / dy : 1e5);
          float tz = D / dz, t = min(min(tx, ty), tz);
          float3 h = float3(p.x + dx * t, p.y + dy * t, dz * t);
          float2 cs = float2(0.242, 0.49), c0 = vEmissiveMapUv - vRoom.xy * cs;
          float fall = 1.0 - 0.4 * h.z / D;
          float3 col = (float3)0;
          if (t >= tz - 1e-3) col = emissiveMap.Sample(emissiveMapSampler, c0 + clamp(h.xy / sz, 0.02, 0.98) * cs).rgb;
          else if (t >= tx - 1e-3) { float s = 0.3 * h.z / D; 
            col = emissiveMap.Sample(emissiveMapSampler, c0 + float2(dx > 0.0 ? 0.98 - s : 0.02 + s, clamp(h.y / sz.y, 0.02, 0.98)) * cs).rgb * 0.6 * fall; }
          else if (dy > 0.0) { float lp = step(0.62, frac(h.z / 1.5 + 0.2)) * step(0.3, frac(h.x / 1.8 + 0.15));
            col = float3(0.3, 0.29, 0.27) * fall + float3(1.7, 1.6, 1.4) * lp; }
          else { float2 q = float2(h.x, h.z) / 0.6; float tl = step(0.05, frac(q.x)) * step(0.05, frac(q.y));
            col = float3(0.36, 0.33, 0.3) * (0.7 + 0.3 * tl) * fall; }
          totalEmissiveRadiance = emissive * col * vColor.r;
        }

	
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
G.aTan = float3(U3.x, U3.y, U4.x);
G.aRoom = float4(U1.x, U1.y, U2.x, U2.y);
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, map, mapSampler, emissiveMap, emissiveMapSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, map, mapSampler, emissiveMap, emissiveMapSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
