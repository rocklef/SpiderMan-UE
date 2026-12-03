
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP 
#define TEXA 
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
struct SB_city {
  float2 vGU;
  float aGV;
  float vGV;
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

void initG() { vGU = (float2)0; aGV = (float)0; vGV = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; diffuse = float3(0.2746773120495699, 0.36130677977297226, 0.43415363616478553); opacity = 1.0; roughness = 0.1; metalness = 0.2; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float gH(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
void vmain() {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	
vGU = uv; vGV = aGV;

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	


}
float3 fmain() {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	
        
        
        float2 pitch = vGV < 0.33 ? float2(1.6, 1.1) : (vGV < 0.66 ? float2(2.4, 1.5) : float2(1.2, 2.2));
        float2 gc = vGU / pitch, gf = frac(gc), gi = floor(gc);
        float2 fw = fwidth(gc) * 1.2;
        float2 bar = float2(0.03, 0.045);
        float fr = 1.0 - (smoothstep(bar.x, bar.x + fw.x, gf.x) * smoothstep(bar.x, bar.x + fw.x, 1.0 - gf.x)
                        * smoothstep(bar.y, bar.y + fw.y, gf.y) * smoothstep(bar.y, bar.y + fw.y, 1.0 - gf.y));
        float h = gH(gi), h2 = gH(gi + 17.3);
        float3 pane = lerp(float3(0.25, 0.29, 0.33), float3(0.32, 0.35, 0.38), step(0.8, h))  * (0.92 + 0.1 * h2); 
        float fam = frac(vGV * 7.13);
        if (fam < 0.34) pane = lerp(float3(0.16, 0.2, 0.25), float3(0.24, 0.28, 0.32), step(0.85, h)) * (0.9 + 0.2 * h2);   
        else if (fam < 0.58) pane = lerp(float3(0.36, 0.38, 0.37), float3(0.44, 0.45, 0.42), step(0.75, h)) * (0.9 + 0.12 * h2); 
        pane *= 0.82 + 0.3 * smoothstep(0.0, 1.0, frac(vGU.x * 0.021 + vGV * 3.0)) ; 
        pane *= 1.0 - 0.18 * smoothstep(0.3, 1.0, frac(vGU.y * 0.07 + h * 0.3));   
        { 
          
          float gd = gH(floor(vGU / 5.0) + vGV * 31.0), gd2 = gH(gi * 0.5 + 3.7);
          pane *= 1.0 - 0.28 * smoothstep(0.55, 0.95, gd * 0.6 + gd2 * 0.5);
          pane *= 1.0 - 0.22 * (1.0 - smoothstep(0.0, 0.22, gf.y)) * (0.5 + 0.5 * h2);
          pane = lerp(pane, float3(0.2, 0.18, 0.14), 0.18 * step(0.9, gd2));
        }
        diffuseColor.rgb = lerp(pane, float3(0.3, 0.31, 0.32), fr * 0.6);
        float gRough = lerp(lerp(0.36, 0.5, step(0.8, h)), 0.6, fr);
        if (fam < 0.34) gRough = lerp(0.5, 0.6, fr); else if (fam < 0.58) gRough = lerp(0.72, 0.8, fr);   
      

	

	

	

	

	roughnessFactor = roughness;
roughnessFactor = gRough;

	metalnessFactor = metalness;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	

	

	

	
totalEmissiveRadiance += float3(0.018, 0.017, 0.015) * (1.0 - fr) * step(h2, 0.7);

	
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
G.aGV = U1.x;
G.vmain();
float3 c = G.fmain();
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
