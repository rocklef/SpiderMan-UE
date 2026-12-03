Texture2D tNoiseS; SamplerState tNoiseSSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, float2 U2, float2 U3, float2 U4, Texture2D tNoiseS, SamplerState tNoiseSSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D tNoiseS, SamplerState tNoiseSSampler
#define TEXA tNoiseS, tNoiseSSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
struct SB_city {
  float4 aS;
  float4 aT;
  float4 vS;
  float4 vT;
  float vSD;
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

void initG() { aS = (float4)0; aT = (float4)0; vS = (float4)0; vT = (float4)0; vSD = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 1.0; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vS = aS; vT = aT; vSD = length((float4(transformed, 1.0)).xyz);


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	

	
      {
        float u = vS.x, d = vS.y, H = vS.z, k = vS.w;
        float n1 = tNoiseS.Sample(tNoiseSSampler, float2(u / 11.0, 0.37)).r * 0.6 + tNoiseS.Sample(tNoiseSSampler, float2(u / 3.1, 0.71)).g * 0.4; 
        float n2 = tNoiseS.Sample(tNoiseSSampler, float2(u / 0.9, d / 70.0 + 0.13)).b * 0.7 + tNoiseS.Sample(tNoiseSSampler, float2(u / 0.37, d / 30.0 + 0.61)).r * 0.3; 
        float len = H * (0.2 + 1.1 * smoothstep(0.3, 0.75, n1));
        float fall = 1.0 - smoothstep(0.0, len, d);
        float streak = smoothstep(0.44, 0.62, n2) * fall;
        float band = (1.0 - smoothstep(0.0, 0.3 + 0.6 * n1, d));                                                  
        float wash = (1.0 - smoothstep(0.0, H * 0.8, d));                                                          
        float dark = k * clamp(streak * 0.75 + band * 0.5 + wash * 0.2, 0.0, 0.8) * smoothstep(820.0, 450.0, vSD)
          * lerp(0.35, 1.0, smoothstep(45.0, 200.0, vSD)); 
        diffuseColor.rgb = ((float3)(1.0)) - dark * float3(0.8, 0.85, 0.93);                                               
        
        
        if (vT.w > 0.0) {
          float fd = smoothstep(900.0, 500.0, vSD);
          float3 tint = lerp(((float3)(1.0)), vT.rgb, fd);
          float b1 = tNoiseS.Sample(tNoiseSSampler, float2(u / 19.0 + 0.21, d / 23.0 + 0.47)).g, b2 = tNoiseS.Sample(tNoiseSSampler, float2(u / 6.0 + 0.6, d / 7.5 + 0.1)).r;
          float blot = smoothstep(0.45, 0.8, b1 * 0.7 + b2 * 0.3);
          float2 pc = floor(float2(u / 4.3, d / 3.1)), pf = frac(float2(u / 4.3, d / 3.1));
          float ph = frac(sin(dot(pc, float2(12.9898, 78.233)) + vT.w * 17.0) * 43758.5453);
          float patchv = (ph < 0.12 && pf.x > 0.1 && pf.y > 0.15 && pf.x < 0.9 && pf.y < 0.85) ? (0.8 + ph * 1.2) : 1.0;
          float gl = frac(sin(vT.w * 91.7) * 4375.5) * H * 0.7 + 2.0;
          float ghost = (1.0 - smoothstep(0.0, 0.25, abs(d - gl))) * step(0.5, frac(vT.w * 7.3));
          diffuseColor.rgb *= tint * (1.0 - vT.w * fd * (0.28 * blot + 0.3 * ghost)) * lerp(1.0, patchv, fd);
        }
        
        
        if (vT.w < 0.0) {
          float g = clamp(d / max(H, 1.0), 0.0, 1.0);
          float wn = tNoiseS.Sample(tNoiseSSampler, float2(u / 9.0 + 0.3, d / 5.0 + 0.8)).g;
          diffuseColor.rgb = ((float3)(1.0)) - k * g * g * (0.85 + 0.3 * wn) * float3(0.52, 0.54, 0.58) * smoothstep(1100.0, 500.0, vSD) * lerp(0.45, 1.0, smoothstep(45.0, 200.0, vSD)); 
        }
      }

	

	

	

	roughnessFactor = roughness;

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
G.aS = float4(U1.x, U1.y, U2.x, U2.y);
G.aT = float4(U3.x, U3.y, U4.x, U4.y);
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, tNoiseS, tNoiseSSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, tNoiseS, tNoiseSSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
