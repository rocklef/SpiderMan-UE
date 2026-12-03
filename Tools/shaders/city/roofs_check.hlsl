Texture2DArray tRoofC; SamplerState tRoofCSampler;
Texture2DArray tRoofN; SamplerState tRoofNSampler;
Texture2D tNoiseR; SamplerState tNoiseRSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, float2 U2, float2 U3, float2 U4, Texture2DArray tRoofC, SamplerState tRoofCSampler, Texture2DArray tRoofN, SamplerState tRoofNSampler, Texture2D tNoiseR, SamplerState tNoiseRSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2DArray tRoofC, SamplerState tRoofCSampler, Texture2DArray tRoofN, SamplerState tRoofNSampler, Texture2D tNoiseR, SamplerState tNoiseRSampler
#define TEXA tRoofC, tRoofCSampler, tRoofN, tRoofNSampler, tNoiseR, tNoiseRSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
#define USE_COLOR
struct SB_city {
  float4 aM;
  float4 aE;
  float2 vRUv;
  float4 vM;
  float4 vE;
  float3 vRWP;
  float3 vRWN;
  float rR;
  float rM;
  float3 rN;
  float ROUGH[19];
  float PONDS[19];
  float SEAM[19];
  float TARP[19];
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

void initG() { aM = (float4)0; aE = (float4)0; vRUv = (float2)0; vM = (float4)0; vE = (float4)0; vRWP = (float3)0; vRWN = (float3)0; rR = (float)0; rM = (float)0; rN = (float3)0; for (int zi_ROUGH = 0; zi_ROUGH < 19; zi_ROUGH++) ROUGH[zi_ROUGH] = (float)0; for (int zi_PONDS = 0; zi_PONDS < 19; zi_PONDS++) PONDS[zi_PONDS] = (float)0; for (int zi_SEAM = 0; zi_SEAM < 19; zi_SEAM++) SEAM[zi_SEAM] = (float)0; for (int zi_TARP = 0; zi_TARP < 19; zi_TARP++) TARP[zi_TARP] = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; ROUGH[0] = 0.92; ROUGH[1] = 0.95; ROUGH[2] = 0.95; ROUGH[3] = 0.60; ROUGH[4] = 0.85; ROUGH[5] = 0.85; ROUGH[6] = 0.80; ROUGH[7] = 0.95; ROUGH[8] = 0.55; ROUGH[9] = 0.90; ROUGH[10] = 0.80; ROUGH[11] = 0.50; ROUGH[12] = 0.75; ROUGH[13] = 0.95; ROUGH[14] = 0.60; ROUGH[15] = 0.22; ROUGH[16] = 0.85; ROUGH[17] = 0.12; ROUGH[18] = 0.60; PONDS[0] = 1.0; PONDS[1] = 0.0; PONDS[2] = 0.0; PONDS[3] = 1.0; PONDS[4] = 1.0; PONDS[5] = 0.0; PONDS[6] = 0.0; PONDS[7] = 0.0; PONDS[8] = 0.0; PONDS[9] = 0.0; PONDS[10] = 1.0; PONDS[11] = 1.0; PONDS[12] = 1.0; PONDS[13] = 0.0; PONDS[14] = 0.0; PONDS[15] = 0.0; PONDS[16] = 0.0; PONDS[17] = 0.0; PONDS[18] = 0.0; SEAM[0] = 0.0; SEAM[1] = 0.0; SEAM[2] = 0.0; SEAM[3] = 3.0; SEAM[4] = 1.0; SEAM[5] = 0.0; SEAM[6] = 0.0; SEAM[7] = 0.0; SEAM[8] = 0.0; SEAM[9] = 0.0; SEAM[10] = 0.0; SEAM[11] = 0.0; SEAM[12] = 0.0; SEAM[13] = 0.0; SEAM[14] = 0.0; SEAM[15] = 0.0; SEAM[16] = 0.0; SEAM[17] = 0.0; SEAM[18] = 0.0; TARP[0] = 1.0; TARP[1] = 0.0; TARP[2] = 0.0; TARP[3] = 1.0; TARP[4] = 1.0; TARP[5] = 0.0; TARP[6] = 0.0; TARP[7] = 0.0; TARP[8] = 0.0; TARP[9] = 0.0; TARP[10] = 1.0; TARP[11] = 1.0; TARP[12] = 1.0; TARP[13] = 0.0; TARP[14] = 0.0; TARP[15] = 0.0; TARP[16] = 0.0; TARP[17] = 0.0; TARP[18] = 0.0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.9; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float rHash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
      vRUv = uv; vM = aM; vE = aE; vRWP = (float4(transformed, 1.0)).xyz; vRWN = normalize(objectNormal);


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	

	diffuseColor *= vColor;
      {
        float3 N = normalize(vRWN);
        rR = 0.85; rM = 0.0; rN = float3(0.0, 0.0, 1.0);
        float cell = vM.x;
        float2 tuv = vRUv * vM.y;
        float3 nz = tNoiseR.Sample(tNoiseRSampler, vRWP.xz / 70.0 + vRWP.y / 130.0).rgb;
        float3 nz2 = tNoiseR.Sample(tNoiseRSampler, vRWP.xz / 13.0 + 0.37).rgb;
        int ci = (int)(cell + 0.5);
        if (cell > -0.5) {
          float3 tc = tRoofC.Sample(tRoofCSampler, float3(tuv, cell)).rgb;
          diffuseColor.rgb *= tc;
          rR = ROUGH[ci];
          rN = tRoofN.Sample(tRoofNSampler, float3(tuv, cell)).xyz * 2.0 - 1.0;
          rN.xy *= 0.8;
        }
        if (vM.w > 0.5) { 
          float rip = tNoiseR.Sample(tNoiseRSampler, vRWP.xz / 3.0).g;
          diffuseColor.rgb = float3(0.09, 0.3, 0.34) * (0.85 + 0.3 * rip); rR = 0.08; 
        }
        if (ci == 12) diffuseColor.rgb *= 1.5; 
        
        diffuseColor.rgb *= (0.86 + 0.26 * nz.r) * (0.94 + 0.12 * nz2.g);
        if (vM.z > 0.0) { 
          
          float d = min(min(vRUv.x - vE.x, vE.z - vRUv.x), min(vRUv.y - vE.y, vE.w - vRUv.y));
          float ed = d + (nz2.b - 0.5) * 0.9;
          diffuseColor.rgb *= lerp(0.4, 1.0, smoothstep(0.0, vM.z * 2.2, ed)); 
          diffuseColor.rgb *= lerp(float3(0.93, 0.9, 0.84), ((float3)(1.0)), smoothstep(0.0, vM.z * 4.0, ed)); 
          
          {
            float2 rsz = max(vE.zw - vE.xy, ((float2)(1.0))), rc = (vRUv - vE.xy) / rsz;
            float ang = rHash(floor(vE.xy * 0.37)) * 6.2832;
            float gdt = dot(rc - 0.5, float2(cos(ang), sin(ang)));
            diffuseColor.rgb *= 1.0 - (0.08 + 0.12 * rHash(floor(vE.zw))) * smoothstep(-0.55, 0.55, gdt);
            float2 dp = vE.xy + rsz * float2(0.25 + 0.5 * rHash(floor(vE.xy) + 1.7), 0.25 + 0.5 * rHash(floor(vE.zw) + 2.9));
            float dd = length(vRUv - dp) + (nz2.r - 0.5) * 1.6;
            float sump = 1.0 - smoothstep(0.4, 2.6 + 1.5 * rHash(floor(vE.xy) + 4.1), dd);
            diffuseColor.rgb *= 1.0 - 0.3 * sump; rR = lerp(rR, 0.35, sump * 0.6);
          }
          
          if (ci >= 0 && ci < 19 && SEAM[ci] > 0.0) {
            float su = vRUv.x / SEAM[ci], sid = floor(su);
            diffuseColor.rgb *= 0.92 + 0.16 * rHash(float2(sid, floor(vE.x * 0.7)));
            float fu = frac(su), fwu = max(fwidth(su), 1e-4);
            float seam = 1.0 - smoothstep(0.0, fwu * 1.2 + 0.02, min(fu, 1.0 - fu));
            float sv = (vRUv.y + rHash(float2(sid, 3.7)) * 12.0) / 12.0, fv = frac(sv), fwv = max(fwidth(sv), 1e-4);
            seam = max(seam, 0.7 * (1.0 - smoothstep(0.0, fwv * 1.2 + 0.004, min(fv, 1.0 - fv))));
            diffuseColor.rgb *= 1.0 - 0.3 * seam * smoothstep(0.6, 0.15, fwu);
          }
          
          if (ci >= 0 && ci < 19 && TARP[ci] > 0.5) {
            float tpn = tNoiseR.Sample(tNoiseRSampler, vRWP.xz / 7.0 + float2(0.23, 0.71)).r * 0.65 + tNoiseR.Sample(tNoiseRSampler, vRWP.zx / 29.0 + 0.5).g * 0.35;
            float tp = smoothstep(0.64, 0.66, tpn);
            diffuseColor.rgb = lerp(diffuseColor.rgb, diffuseColor.rgb * 0.28 + ((float3)(0.012)), tp * 0.85); rR = lerp(rR, 0.5, tp);
          }
          
          float3 w1 = tNoiseR.Sample(tNoiseRSampler, vRWP.xz / 41.0 + 0.13).rgb;
          float3 w2 = tNoiseR.Sample(tNoiseRSampler, vRWP.zx / 17.0 + 0.71).rgb;
          float stain = smoothstep(0.52, 0.8, w1.g * 0.55 + w2.r * 0.45);
          diffuseColor.rgb *= 1.0 - 0.26 * stain;
          diffuseColor.rgb *= lerp(((float3)(1.0)), float3(1.03, 1.0, 0.95), smoothstep(0.55, 0.85, w2.b)); 
          
          
          float2 pg = float2(6.0 + 3.0 * rHash(floor(vE.xy)), 4.5 + 3.0 * rHash(floor(vE.zw)));
          float2 pc = floor(vRUv / pg), pf = frac(vRUv / pg);
          float ph = frac(sin(dot(pc, float2(12.9898, 78.233)) + dot(floor(vE.xy), float2(0.0137, 0.0291))) * 43758.5453);
          float2 pa = float2(0.05 + 0.3 * rHash(pc + 3.1), 0.05 + 0.3 * rHash(pc + 7.7)), pb = float2(0.6 + 0.35 * rHash(pc + 1.3), 0.55 + 0.4 * rHash(pc + 5.9));
          if (ci >= 0 && ci < 19 && TARP[ci] > 0.5 && ph < 0.07 && pf.x > pa.x && pf.y > pa.y && pf.x < pb.x && pf.y < pb.y) { diffuseColor.rgb *= 0.7 + ph * 5.0; rR = min(1.0, rR + 0.05); }
          
          if (ci >= 0 && ci < 19 && PONDS[ci] > 0.5) {
            float pw = tNoiseR.Sample(tNoiseRSampler, vRWP.xz / 9.0 + float2(0.61, 0.27)).b * 0.7 + w1.r * 0.3;
            float pond = smoothstep(0.66, 0.72, pw), rim = smoothstep(0.6, 0.66, pw) - pond;
            diffuseColor.rgb *= (1.0 - 0.32 * pond) * (1.0 + 0.1 * rim);
            rR = lerp(rR, 0.18, pond); rN = normalize(lerp(rN, float3(0.0, 0.0, 1.0), pond));
          }
        } else { 
          float hb = vRWP.y - vE.x;
          diffuseColor.rgb *= lerp(0.55, 1.0, smoothstep(0.0, 0.45, hb));
          if (abs(N.y) < 0.5) {
            diffuseColor.rgb *= 1.0 - 0.22 * smoothstep(0.55, 0.9, tNoiseR.Sample(tNoiseRSampler, float2((vRWP.x + vRWP.z) * 0.7, vRWP.y * 0.06)).g);
            
            if (ci == 8 || ci == 14) {
              float rn = tNoiseR.Sample(tNoiseRSampler, float2((vRWP.x - vRWP.z) * 1.7 + 0.13, vRWP.y * 0.09 + 0.41)).r * 0.7 + nz2.b * 0.3;
              diffuseColor.rgb *= lerp(((float3)(1.0)), float3(0.86, 0.7, 0.55), smoothstep(0.58, 0.82, rn) * 0.75);
            }
          } else if (vM.w < 0.5) { 
            float tb = tNoiseR.Sample(tNoiseRSampler, vRWP.xz / 2.3 + 0.57).g;
            diffuseColor.rgb *= (0.9 + 0.16 * tb) * lerp(((float3)(1.0)), float3(0.9, 0.8, 0.68), smoothstep(0.66, 0.86, nz2.r) * 0.6);
          }
          if (ci == 15 || ci == 17) rM = 0.2;
        }
        diffuseColor.rgb = lerp(((float3)(dot(diffuseColor.rgb, float3(0.2126, 0.7152, 0.0722)))), diffuseColor.rgb, 0.64); 
      }

	

	

	

	roughnessFactor = rR;

	metalnessFactor = rM;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	
      { float3 Nw = normalize(vRWN); float3 Tw, Bw;
        if (abs(Nw.y) > 0.5) { Tw = float3(1.0, 0.0, 0.0); Bw = float3(0.0, 0.0, -1.0); } else { Tw = normalize(cross(float3(0.0, 1.0, 0.0), Nw)); Bw = float3(0.0, 1.0, 0.0); }
        float3 nw = normalize(Tw * rN.x + Bw * rN.y + Nw * rN.z);
        if (rN.z < 0.9999) normal = normalize((float4(nw, 0.0)).xyz); }

	

	

	

	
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
G.aM = float4(U3.x, U3.y, U4.x, U4.y);
G.aE = float4(U1.x, U1.y, U2.x, U2.y);
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, tRoofC, tRoofCSampler, tRoofN, tRoofNSampler, tNoiseR, tNoiseRSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, tRoofC, tRoofCSampler, tRoofN, tRoofNSampler, tNoiseR, tNoiseRSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
