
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
  float3 vPW;
  float3 vPN;
  float pOpq;
  float pH;
  float pH2;
  float pH3;
  float3 pInt;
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

void initG() { vPW = (float3)0; vPN = (float3)0; pOpq = (float)0; pH = (float)0; pH2 = (float)0; pH3 = (float)0; pInt = (float3)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; pOpq = 0.0; pH = 0.0; pH2 = 0.0; pH3 = 0.0; pInt = ((float3)(0.0)); diffuse = float3(0.011612245176281512, 0.012286488353353374, 0.011612245176281512); opacity = 1.0; roughness = 0.1; metalness = 0.85; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float ph(float2 p) { return frac(sin(dot(p, float2(41.37, 289.11))) * 23758.5453); }
void vmain() {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vPW = (float4(transformed, 1.0)).xyz; vPN = normalize(objectNormal);


}
float3 fmain() {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	
      {
        float3 n = normalize(vPN), tW = normalize(cross(float3(0.0, 1.0, 0.0), n) + ((float3)(1e-4)));
        float u = dot(vPW, tW), fl = (vPW.y - 5.40) / 4.00;
        float fy = frac(fl), fu = frac(u / 1.52);
        float2 id = float2(floor(u / 1.52) + n.x * 17.0 + n.z * 31.0, floor(fl));
        pH = ph(id); pH2 = ph(id + 7.3); pH3 = ph(float2(floor(u / (1.52 * 3.0)), id.y) + 3.1);   
        float fwU = fwidth(u / 1.52) + 1e-4, fwY = fwidth(fl) + 1e-4;
        float mull = max(1.0 - smoothstep(0.025, 0.025 + fwU * 1.5, min(fu, 1.0 - fu)), 1.0 - smoothstep(0.012, 0.012 + fwY * 1.5, abs(fy - 0.235)));
        float span = 1.0 - smoothstep(0.215, 0.215 + fwY, fy);                    
        pOpq = max(span, mull);
        
        float3 V = normalize(vPW - cameraPosition);
        float cv = max(dot(V, -n), 0.06);
        float yF = 5.40 + floor(fl) * 4.00 + 0.95, yC = yF + 2.85;
        float tB = 6.0 / cv, tC = V.y > 0.001 ? (yC - vPW.y) / V.y : 1e5, tF = V.y < -0.001 ? (yF - vPW.y) / V.y : 1e5;
        float lit = step(0.35, pH3);
        float3 col = (float3)0;
        if (tC < tB && tC < tF) { float3 h = vPW + V * tC; float lx = abs(frac(dot(h, tW) / 1.5) - 0.5), lz = abs(frac(dot(h, n) / 2.4) - 0.5);
          col = ((float3)(0.1)) + lit * float3(0.95, 0.97, 1.0) * 0.55 * (1.0 - smoothstep(0.12, 0.16, lx)) * (1.0 - smoothstep(0.3, 0.34, lz)); }
        else if (tF < tB) { float3 h = vPW + V * tF; col = float3(0.06, 0.06, 0.065) * (0.7 + 0.6 * exp(-tF * 0.2)); }
        else { float3 h = vPW + V * tB; float hy = h.y - yF; float bx = dot(h, tW);
          col = lerp(float3(0.16, 0.16, 0.15), float3(0.24, 0.22, 0.19), ph(float2(floor(bx / 4.0), id.y)));
          float desk = step(0.0, hy) * step(hy, 0.78) * step(0.25, frac(bx / 2.6)); col = lerp(col, ((float3)(0.05)), desk * 0.8);
          col *= 0.5 + 0.5 * lit; }
        col *= 0.35 + 0.65 * lit;
        
        
        
        float bl = pH3 > 0.62 ? 0.2 + 0.25 * floor(ph(float2(floor(u / (1.52 * 3.0)), id.y) + 1.9) * 3.0) : 0.0;
        float wy = (fy - 0.235) / 0.765;
        float blind = step(1.0 - bl, wy);
        float slat = lerp(0.92, 0.85 + 0.15 * step(0.5, frac(vPW.y * 18.0)), 1.0 - smoothstep(0.15, 0.4, fwidth(vPW.y * 18.0)));
        pInt = lerp(col, ((float3)(0.0)), blind);
        diffuseColor.rgb = lerp(diffuseColor.rgb * (0.75 + 0.5 * pH), float3(0.17, 0.155, 0.13) * slat * (0.9 + 0.15 * pH2), blind * 0.85); 
        pOpq = max(pOpq, blind * 0.7);
        diffuseColor.rgb = lerp(diffuseColor.rgb, span > 0.5 ? float3(0.075, 0.068, 0.058) : float3(0.1, 0.09, 0.075), max(span, mull));
      }

	

	

	

	

	roughnessFactor = roughness;
roughnessFactor = lerp(0.05 + 0.18 * pH * pH, 0.55, pOpq);

	metalnessFactor = metalness;
metalnessFactor = lerp(0.85, 0.25, pOpq);

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	
        normal = normalize(normal + float3(pH - 0.5, pH2 - 0.5, 0.0) * 0.045 * (1.0 - pOpq));   

	

	

	
        {
          float cv2 = max(dot(normalize(cameraPosition - vPW), normalize(vPN)), 0.0);
          float fres = 0.06 + 0.94 * pow(1.0 - cv2, 5.0);
          totalEmissiveRadiance += pInt * (1.0 - fres) * (1.0 - pOpq) * 0.55;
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
