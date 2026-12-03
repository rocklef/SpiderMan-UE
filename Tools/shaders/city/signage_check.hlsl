Texture2D map; SamplerState mapSampler;
Texture2D tSigns; SamplerState tSignsSampler;
Texture2D tNoiseS; SamplerState tNoiseSSampler;
Texture2D tArt; SamplerState tArtSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, float2 U2, Texture2D map, SamplerState mapSampler, Texture2D tSigns, SamplerState tSignsSampler, Texture2D tNoiseS, SamplerState tNoiseSSampler, Texture2D tArt, SamplerState tArtSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D map, SamplerState mapSampler, Texture2D tSigns, SamplerState tSignsSampler, Texture2D tNoiseS, SamplerState tNoiseSSampler, Texture2D tArt, SamplerState tArtSampler
#define TEXA map, mapSampler, tSigns, tSignsSampler, tNoiseS, tNoiseSSampler, tArt, tArtSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
#define USE_COLOR
#define USE_MAP
struct SB_city {
  float2 aSig;
  float2 aLoc;
  float2 vSig;
  float2 vLoc;
  float3 vWPs;
  float sgR;
  float sgM;
  float3 sgE;
  float uNightK;
  float uScreenK;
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

void initG() { aSig = (float2)0; aLoc = (float2)0; vSig = (float2)0; vLoc = (float2)0; vWPs = (float3)0; sgR = (float)0; sgM = (float)0; sgE = (float3)0; uNightK = (float)0; uScreenK = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; uNightK = 0.0; uScreenK = 0.8571428571428571; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.6; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vSig = aSig; vLoc = aLoc; vWPs = (float4(transformed, 1.0)).xyz;


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	

	diffuseColor *= vColor;
      int K = (int)(vSig.x + 0.5);
      float4 tx = ((float4)(1.0));
      sgR = 0.55; sgM = 0.0; sgE = ((float3)(0.0));
      float2 ledF = ((float2)(0.0)); float ledAA = 0.0;
      if (K == 3) { 
        float2 lp = vMapUv * 1024.0; ledF = frac(lp) - 0.5;
        ledAA = clamp(1.6 - 2.2 * max(fwidth(lp.x), fwidth(lp.y)), 0.0, 1.0);
        tx = map.Sample(mapSampler, lerp(vMapUv, (floor(lp) + 0.5) / 1024.0, ledAA));
      } else if (K > 0 && K != 6 && K != 7) tx = vMapUv.x > 3.5 ? tArt.Sample(tArtSampler, vMapUv - float2(4.0, 0.0)) : vMapUv.x > 1.5 ? tSigns.Sample(tSignsSampler, vMapUv - float2(2.0, 0.0)) : map.Sample(mapSampler, vMapUv);
      float3 nzA = tNoiseS.Sample(tNoiseSSampler, (vWPs.xz + vWPs.yy * float2(0.7, -0.4)) / 9.0).rgb;
      float3 nzB = tNoiseS.Sample(tNoiseSSampler, (vWPs.xz * 0.6 + vWPs.yy * float2(-0.5, 0.8)) / 1.7).rgb;
      float lum = dot(tx.rgb, float3(0.2126, 0.7152, 0.0722));
      if (K == 0) { sgR = 0.5 + 0.3 * nzB.r; sgM = 0.35; diffuseColor.rgb *= 0.85 + 0.3 * nzA.g; }
      else if (K == 1) { 
        tx.rgb = lerp(tx.rgb, ((float3)(lum)), 0.32) * 0.86 + 0.02;
        tx.rgb = lerp(tx.rgb, ((float3)(lum * 0.85 + 0.1)), smoothstep(0.35, 0.8, nzA.b) * 0.16 + 0.08 * vLoc.y);
        float stk = smoothstep(0.55, 0.9, tNoiseS.Sample(tNoiseSSampler, float2(vWPs.x + vWPs.z, vWPs.y * 0.08) * 0.35).g) * (0.35 + 0.65 * vLoc.y);
        tx.rgb *= 1.0 - 0.24 * stk;
        float2 ed = min(vLoc, 1.0 - vLoc);
        float edg = 1.0 - smoothstep(0.004, 0.035, min(ed.x, ed.y * 0.5) + 0.018 * (nzB.r - 0.5));
        tx.rgb = lerp(tx.rgb, tx.rgb * 0.5 + float3(0.035, 0.032, 0.028), edg * 0.75);
        diffuseColor.rgb *= tx.rgb; sgR = 0.48 + 0.34 * nzB.g;
      } else if (K == 2) { 
        
        
        tx.rgb = lerp(tx.rgb, ((float3)(lum)), 0.45) * 0.66 + 0.05;
        tx.rgb = min(tx.rgb, ((float3)(0.6))) * lerp(((float3)(1.0)), diffuseColor.rgb / max(dot(diffuseColor.rgb, ((float3)(0.333))), 0.05), 0.18);
        tx.rgb = lerp(tx.rgb, ((float3)(dot(tx.rgb, ((float3)(0.333))))) * 1.08 + 0.02, 0.35 * smoothstep(0.3, 1.0, vLoc.y));
        float course = abs(frac(vWPs.y / 0.0762) - 0.5), fw = fwidth(vWPs.y / 0.0762);
        tx.rgb *= 1.0 - 0.2 * smoothstep(0.4, 0.5, course) * clamp(1.0 - fw * 3.0, 0.0, 1.0);
        float peel = smoothstep(0.6, 0.76, nzA.r * 0.7 + nzB.g * 0.45 + 0.08 * (vLoc.y - 0.5));
        diffuseColor.rgb = lerp(tx.rgb, diffuseColor.rgb, min(1.0, peel * 0.9 + 0.1));
        sgR = 0.88;
      } else if (K == 3) { 
        float dio = 1.0 - smoothstep(0.26, 0.42, max(abs(ledF.x), abs(ledF.y)));
        float grid = lerp(1.0, dio * 1.55, ledAA);
        sgE = tx.rgb * vSig.y * grid; diffuseColor.rgb *= tx.rgb * 0.12; sgR = 0.25;
      } else if (K == 6) { 
        float2 bf = frac(vMapUv) - 0.5; float bw = max(fwidth(vMapUv.x), fwidth(vMapUv.y));
        float bulb = 1.0 - smoothstep(0.2, 0.34, length(bf));
        bulb = lerp(bulb, 0.3, clamp(bw * 1.5 - 0.3, 0.0, 1.0));
        float flick = 0.85 + 0.15 * frac(sin(dot(floor(vMapUv) + vWPs.xz, float2(12.9898, 78.233))) * 43758.5453);
        sgE = float3(1.0, 0.78, 0.46) * vSig.y * bulb * flick; diffuseColor.rgb = lerp(diffuseColor.rgb, float3(0.9, 0.8, 0.6), bulb); sgR = lerp(0.5, 0.15, bulb);
      } else if (K == 4) { 
        sgE = tx.rgb * vSig.y; diffuseColor.rgb *= tx.rgb * 0.85; sgR = 0.35;
      } else if (K == 7) { 
        float st = vSig.y > 0.5 ? step(0.5, frac(vLoc.x * vSig.y)) : 0.0;
        diffuseColor.rgb = lerp(diffuseColor.rgb, float3(0.62, 0.58, 0.5), st * 0.85) * (0.82 + 0.3 * nzB.g) * (1.0 - 0.18 * smoothstep(0.5, 0.85, nzA.r));
        sgR = 0.88;
      } else if (K == 8) { 
        if (smoothstep(0.3, 0.5, lum) < 0.5) { _discard = 1.0; return float3(0, 0, 0); }
        diffuseColor.rgb *= 0.8 + 0.3 * nzB.r; sgM = 0.85; sgR = 0.32 + 0.2 * nzA.g;
      } else if (K == 9) { 
        if (smoothstep(0.28, 0.42, lum) < 0.5) { _discard = 1.0; return float3(0, 0, 0); }
        diffuseColor.rgb = tx.rgb * (0.78 + 0.25 * nzB.r); sgM = tx.r > tx.b * 1.4 ? 0.6 : 0.0; sgR = 0.38 + 0.2 * nzA.g;
        sgE = tx.rgb * 0.35 * uNightK; 
      } else { 
        float3 brd = vMapUv.x > 3.5 ? tArt.Sample(tArtSampler, vMapUv - float2(4.0, 0.0), 5.0).rgb : tSigns.Sample(tSignsSampler, vMapUv - float2(2.0, 0.0), 5.0).rgb; 
        float lumL = smoothstep(0.1, 0.24, abs(lum - dot(brd, float3(0.2126, 0.7152, 0.0722)))); 
        tx.rgb = lerp(tx.rgb, ((float3)(lum)), 0.5);
        float bc = vWPs.y / 0.0762, row = floor(bc);
        float hx = (vWPs.x + vWPs.z) / 0.2032 + 0.5 * gmod(row, 2.0);
        float bh = frac(sin(dot(float2(floor(hx), row), float2(12.9898, 78.233))) * 43758.5453);
        float nearB = clamp(1.4 - 3.0 * max(fwidth(bc), fwidth(hx) * 0.4), 0.0, 1.0);
        float wear = smoothstep(0.3, 0.85, nzA.r * 0.6 + nzB.b * 0.5 + 0.2 * (0.5 - vLoc.y));
        float cov = lerp(0.04, 0.97, lumL)  * (1.0 - 0.7 * wear) * clamp(vSig.y * 1.7, 0.0, 1.2);
        float val = lerp(nzB.g, 0.5 * nzB.g + 0.5 * bh, nearB);
        float fb = frac(bc), fh = frac(hx);
        float mj = max(1.0 - smoothstep(0.035, 0.07, min(fb, 1.0 - fb)), 1.0 - smoothstep(0.012, 0.025, min(fh, 1.0 - fh)));
        if (val > cov || mj * nearB > 0.6) { _discard = 1.0; return float3(0, 0, 0); }
        
        
        
        
        float3 gp = min(tx.rgb * 0.58 + 0.04, ((float3)(0.46))) * lerp(((float3)(1.0)), diffuseColor.rgb / max(dot(diffuseColor.rgb, ((float3)(0.333))), 0.05), 0.45);
        diffuseColor.rgb = lerp(gp, diffuseColor.rgb, min(0.94, 0.5 + 0.35 * wear + 0.15 * bh * nearB + 0.2 * (1.0 - nearB))); sgR = 0.92;
      }

	

	

	

	roughnessFactor = sgR;

	metalnessFactor = sgM;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	

	

	

	
if (K == 3 || K == 4) sgE *= uScreenK * (K == 4 ? lerp(1.0, 1.7, uNightK) : 1.0); 
if (uNightK > 0.0) { if (K == 1) sgE += diffuseColor.rgb * uNightK * 0.28 * (0.5 + 0.5 * smoothstep(0.2, 1.0, vLoc.y)); }
totalEmissiveRadiance += sgE;

	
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
G.aSig = float2(U2.x, U2.y);
G.aLoc = float2(U1.x, U1.y);
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, map, mapSampler, tSigns, tSignsSampler, tNoiseS, tNoiseSSampler, tArt, tArtSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, map, mapSampler, tSigns, tSignsSampler, tNoiseS, tNoiseSSampler, tArt, tArtSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
