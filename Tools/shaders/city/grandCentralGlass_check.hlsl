
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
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
  float3 vGWp;
  float3 vGNp;
  float vGMull;
  float3 gInt;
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

void initG() { vGU = (float2)0; vGWp = (float3)0; vGNp = (float3)0; vGMull = (float)0; gInt = (float3)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; vGMull = 0.0; gInt = ((float3)(0.0)); diffuse = float3(0.07421356837213867, 0.09758734713304495, 0.09530746662221588); opacity = 1.0; roughness = 0.1; metalness = 0.6; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float gGrid(float2 q, float2 per, float2 w) { float2 g = q / per; float2 fw = fwidth(g) + 1e-4; float2 d = abs(frac(g) - 0.5) * 2.0;
        return max(smoothstep(1.0 - w.x - fw.x * 2.0, 1.0 - w.x, d.x), smoothstep(1.0 - w.y - fw.y * 2.0, 1.0 - w.y, d.y)) * (1.0 - smoothstep(0.3, 0.7, max(fw.x, fw.y))); }
void vmain() {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	
vGU = uv;

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vGWp = (float4(transformed, 1.0)).xyz; vGNp = normalize(objectNormal);


}
float3 fmain() {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	
      {
        
        float mull = gGrid(vGU, float2(0.5, 0.65), float2(0.1, 0.08));
        float3 V = normalize(vGWp - cameraPosition), n = normalize(vGNp);
        float cv = max(dot(V, -n), 0.08);
        float3 tW = normalize(cross(float3(0.0, 1.0, 0.0), n) + ((float3)(1e-4)));
        
        float3 h1 = vGWp + V * (1.2 / cv);
        float m1 = gGrid(float2(dot(h1, tW), h1.y), float2(1.0, 1.3), float2(0.12, 0.1));
        
        float tb = 30.0 / cv, tf = V.y < -0.01 ? (vGWp.y - 1.0) / -V.y : 1e5;
        float3 col = (float3)0;
        if (tf < tb) {
          float3 hf = vGWp + V * tf;
          float2 fq = float2(dot(hf, tW), dot(hf, n));
          float tile = gGrid(fq, float2(1.6, 1.6), float2(0.04, 0.04));
          col = float3(0.34, 0.28, 0.2) * (0.85 + 0.15 * sin(fq.x * 0.37) * sin(fq.y * 0.29)) * (1.0 - 0.3 * tile);
          col *= 0.55 + 0.45 * exp(-tf * 0.02);
        } else {
          float3 hb = vGWp + V * tb;
          float2 bq = float2(dot(hb, tW), hb.y);
          col = float3(0.2, 0.15, 0.1) * (0.7 + 0.3 * smoothstep(20.0, 4.0, bq.y));            
          float ax = gmod(bq.x + 7.5, 15.0) - 7.5;                                            
          float arch = step(abs(ax), 4.0) * step(9.0, bq.y) * step(bq.y, 21.0 + sqrt(max(0.0, 16.0 - ax * ax)));
          col = lerp(col, float3(0.34, 0.36, 0.38), arch * (1.0 - 0.6 * gGrid(bq, float2(1.0, 1.3), float2(0.14, 0.12))));
          float2 ch = float2(gmod(bq.x, 7.5) - 3.75, bq.y - 12.5);                                  
          col += float3(1.0, 0.72, 0.4) * 0.9 * exp(-dot(ch, ch) * 0.9);
          col += float3(0.45, 0.4, 0.3) * smoothstep(24.0, 30.0, bq.y) * 0.4;                    
        }
        col *= 1.0 - 0.55 * m1;
        gInt = col;
        diffuseColor.rgb = lerp(diffuseColor.rgb, float3(0.42, 0.47, 0.44), mull * 0.45); 
        vGMull = mull;
      }

	

	

	

	

	roughnessFactor = roughness;
roughnessFactor = lerp(roughnessFactor, 0.6, vGMull);

	metalnessFactor = metalness;
metalnessFactor = lerp(metalnessFactor, 0.2, vGMull);

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	

	

	

	
        {
          float cv2 = max(dot(normalize(cameraPosition - vGWp), normalize(vGNp)), 0.0);
          float fres = 0.08 + 0.92 * pow(1.0 - cv2, 5.0);
          totalEmissiveRadiance += gInt * (1.0 - fres) * (1.0 - vGMull * 0.5) * 1.15;  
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

G.vmain();
float3 c = G.fmain();
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
