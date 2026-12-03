Texture2D tGN; SamplerState tGNSampler;
Texture2DArray tGWC; SamplerState tGWCSampler;
Texture2DArray tGWH; SamplerState tGWHSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, Texture2D tGN, SamplerState tGNSampler, Texture2DArray tGWC, SamplerState tGWCSampler, Texture2DArray tGWH, SamplerState tGWHSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D tGN, SamplerState tGNSampler, Texture2DArray tGWC, SamplerState tGWCSampler, Texture2DArray tGWH, SamplerState tGWHSampler
#define TEXA tGN, tGNSampler, tGWC, tGWCSampler, tGWH, tGWHSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
#define USE_COLOR
struct SB_city {
  float aPart;
  float vGP;
  float3 vGW;
  float3 vGN;
  float gV;
  float gH;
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

void initG() { aPart = (float)0; vGP = (float)0; vGW = (float3)0; vGN = (float3)0; gV = (float)0; gH = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; gV = 0.0; gH = 0.0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.86; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float gh(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
float3 gcPerturb(float3 surf_pos, float3 surf_norm, float2 dHdxy, float faceDir) {
        float3 vSigmaX = normalize(ddx(surf_pos)), vSigmaY = normalize(ddy(surf_pos)), vN = surf_norm;
        float3 R1 = cross(vSigmaY, vN), R2 = cross(vN, vSigmaX);
        float fDet = dot(vSigmaX, R1) * faceDir;
        float3 vGrad = sign(fDet) * (dHdxy.x * R1 + dHdxy.y * R2);
        return normalize(abs(fDet) * surf_norm - vGrad);
      }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vGP = aPart; vGW = (float4(transformed, 1.0)).xyz; vGN = normalize(objectNormal);


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	
      {
        float3 an = abs(vGN);
        float2 q = an.x > an.z ? vGW.zy : vGW.xy; if (an.y > 0.7) q = vGW.xz;
        float3 nz = tGN.Sample(tGNSampler, q / 13.0).rgb, nz2 = tGN.Sample(tGNSampler, q / 2.7 + 0.31).rgb;
        int part = (int)(vGP + 0.5);
        float3 c = diffuseColor.rgb;
        if (part == 0) {
          
          float cy = q.y / 0.62, row = floor(cy), cx = q.x / 1.25 + 0.5 * gmod(row, 2.0);
          float2 f = float2(frac(cx), frac(cy)); float2 fw = fwidth(float2(cx, cy)) * 1.5 + 1e-4;
          float joint = max(1.0 - smoothstep(0.0, 0.025 + fw.x, min(f.x, 1.0 - f.x)), 1.0 - smoothstep(0.0, 0.035 + fw.y, min(f.y, 1.0 - f.y)));
          joint *= (1.0 - smoothstep(0.15, 0.5, max(fw.x, fw.y))) * (1.0 - an.y);
          float blk = gh(floor(float2(cx, cy)));
          c *= (0.94 + 0.07 * blk) * (0.86 + 0.22 * nz.r) * (0.94 + 0.08 * nz2.g);
          c *= 1.0 - 0.17 * joint;
          
          float rus = (1.0 - smoothstep(8.4, 8.8, vGW.y)) * (1.0 - an.y);
          float jr = 1.0 - smoothstep(0.0, 0.07 + fw.y, min(f.y, 1.0 - f.y));
          c *= 1.0 - 0.22 * jr * rus;
          gH = -0.018 * joint - 0.05 * jr * rus;
          
          float stk = tGN.Sample(tGNSampler, float2(q.x / 1.9, vGW.y / 34.0) + 0.17).r;
          c *= 1.0 - 0.22 * smoothstep(0.45, 0.8, stk) * (1.0 - an.y); 
        } else if (part == 1 || part == 3 || part == 7) {
          c *= (0.88 + 0.2 * nz.r) * (0.94 + 0.08 * nz2.g);
          if (part == 7) { 
            float az = atan2(vGN.z, vGN.x) * 12.0 / 3.14159265;
            float fl = abs(frac(az) - 0.5) * 2.0;           
            float cav = smoothstep(0.15, 0.95, fl);
            gH = -0.06 * cav;
            c *= 1.0 - 0.2 * cav * (1.0 - an.y);
          }
        } else if (part == 8) {
          
          float up = clamp(vGN.y * 0.5 + 0.5, 0.0, 1.0);
          float n1 = tGN.Sample(tGNSampler, vGW.xy / 0.9 + vGW.z * 0.31).g, n2 = tGN.Sample(tGNSampler, float2(vGW.x / 0.35 + vGW.z * 0.2, vGW.y / 3.0) + 0.21).r;
          gV = clamp(smoothstep(0.45, 0.95, up) * 0.75 + smoothstep(0.5, 0.78, n2) * 0.55 + (n1 - 0.5) * 0.5, 0.0, 1.0);
          c = lerp(c * (0.75 + 0.45 * n1), float3(0.33, 0.45, 0.38) * (0.85 + 0.3 * n2), gV * 0.8);
        } else if (part == 2) {
          
          float st = tGN.Sample(tGNSampler, float2(q.x / 3.0, vGW.y / 40.0)).g;
          float st2 = tGN.Sample(tGNSampler, float2(q.x / 0.9, q.y / 14.0) + 0.5).b;
          c *= (0.72 + 0.34 * st) * (0.85 + 0.25 * st2) * (0.9 + 0.15 * nz2.r);
          c = lerp(c, ((float3)(dot(c, ((float3)(0.33))))), 0.25);   
          float sw = fwidth(q.x / 1.2) * 1.5 + 1e-4;
          float seam = smoothstep(0.9 - sw, 0.9, abs(frac(q.x / 1.2) - 0.5) * 2.0) * (1.0 - smoothstep(0.1, 0.4, sw));
          c *= 1.0 - 0.12 * seam;
          
          
          
          
          float cb = tGN.Sample(tGNSampler, q / 9.0 + 0.37).r, cr = tGN.Sample(tGNSampler, float2(q.x / 1.6, vGW.y / 22.0) + 0.61).g;
          float crust = clamp(smoothstep(0.3, 0.72, cb) * 0.7 + smoothstep(0.35, 0.8, cr) * 0.55 - 0.1, 0.0, 1.0);
          float3 bare = float3(0.24, 0.2, 0.15) * (0.8 + 0.4 * st2);
          float3 verd = float3(0.43, 0.52, 0.46) * (0.82 + 0.3 * st) * (0.9 + 0.2 * cr);
          c = lerp(bare, verd, crust) * (0.9 + 0.12 * nz2.r);
          c *= 1.0 - 0.3 * (1.0 - smoothstep(0.0, 3.5, vGW.y - 31.2));   
          c *= 1.0 - 0.12 * seam;
          gV = crust;
        } else if (part == 6) {
          c *= (0.7 + 0.5 * tGN.Sample(tGNSampler, vGW.xz / 1.3 + vGW.y * 0.3).g) * (0.8 + 0.3 * nz2.r);
        } else if (part == 4) {
          c *= (0.85 + 0.25 * nz.r) * (0.92 + 0.12 * nz2.b);
          
          float2 pc = floor(vGW.xz / float2(3.1, 4.3)); float ph = gh(pc), ph2 = gh(pc + 7.0);
          float2 pf = frac(vGW.xz / float2(3.1, 4.3));
          float pm = step(0.84, ph) * step(0.12, pf.x) * step(pf.x, 0.88) * step(0.1, pf.y) * step(pf.y, 0.82);
          c *= lerp(1.0, ph2 > 0.5 ? 0.78 : 1.12, pm);
          c *= 1.0 - 0.22 * smoothstep(0.62, 0.8, tGN.Sample(tGNSampler, vGW.xz / 5.3 + 0.21).b);
          float jn = abs(frac(vGW.z / 9.0) - 0.5) * 2.0; c *= 1.0 - 0.3 * smoothstep(0.975, 0.995, jn);
          
          
          float lx = vGW.x - 430.0;
          if (abs(lx) < 3.7) {
            float lc = abs(abs(lx) - 1.8);                       
            float wn = tGN.Sample(tGNSampler, float2(lx * 0.5, vGW.z / 23.0) + 0.43).r;
            float wheel = 1.0 - smoothstep(0.18, 0.5, abs(lc - 0.85));
            c *= 1.0 - 0.14 * wheel * (0.6 + 0.6 * wn);
            float drip = (1.0 - smoothstep(0.1, 0.35, lc)) * smoothstep(0.45, 0.75, tGN.Sample(tGNSampler, float2(lx * 0.9, vGW.z / 3.1) + 0.11).g);
            c *= 1.0 - 0.28 * drip;
            float gut = 1.0 - smoothstep(0.0, 0.45, 3.6 - abs(lx));
            c *= 1.0 - 0.35 * gut * (0.7 + 0.3 * wn);
          }
        }
        
        if (part == 0 || part == 1 || part == 3 || part == 7) {
          c *= 1.0 - 0.2 * smoothstep(0.55, 0.85, nz.b) * (1.0 - an.y);
          c *= lerp(0.78, 1.0, smoothstep(0.0, 4.0, vGW.y));
          
          
          float wall = 1.0 - an.y;
          float dC = 26.60 - vGW.y, dA = 37.50 - vGW.y, dT = 7.80 - vGW.y;
          float ao = 0.34 * step(0.0, dC) * exp(-max(dC, 0.0) * 1.1) + 0.26 * step(0.0, dA) * step(vGW.y, 38.5) * exp(-max(dA, 0.0) * 1.4) + 0.3 * step(0.0, dT) * exp(-max(dT, 0.0) * 0.9); 
          float colS = tGN.Sample(tGNSampler, float2(q.x / 0.55, 0.37)).g, colS2 = tGN.Sample(tGNSampler, float2(q.x / 2.3, 0.71)).b;
          float streak = smoothstep(0.52, 0.8, colS) * (0.6 + 0.6 * colS2);
          float run = step(0.0, dC) * exp(-max(dC, 0.0) / 7.0) + step(0.0, dA) * step(vGW.y, 38.5) * exp(-max(dA, 0.0) / 3.0);
          c *= (1.0 - ao * wall) * (1.0 - 0.3 * streak * run * wall);
          c = lerp(c, c * float3(0.93, 0.95, 0.98), 0.5 * smoothstep(12.0, 30.0, vGW.y) * wall);   
          
          
          
          float3 gs = tGWC.Sample(tGWCSampler, float3(q / 2.4 + 0.13, 14.0)).rgb, gm = tGWC.SampleLevel(tGWCSampler, float3(0.5, 0.5, 14.0), 10.0).rgb;
          c *= lerp(1.0, clamp(dot(gs, ((float3)(0.333))) / max(dot(gm, ((float3)(0.333))), 0.05), 0.7, 1.3), 0.65);
          float sc = floor(q.x / 1.7), sr = gh(float2(sc, 3.1)), sLen = 3.0 + 11.0 * sr;
          float sy = (vGW.y > 26.60 ? 37.50 : 26.60) - vGW.y;
          float2 sq = float2(frac(q.x / 1.7), sy / sLen);
          float sm = (sq.y > 0.0 && sq.y < 1.0) ? tGWH.Sample(tGWHSampler, float3((gmod(sc, 8.0) + clamp(sq.x, 0.02, 0.98)) / 8.0, 1.0 - sq.y, 16.0)).r : 0.0;
          c *= 1.0 - 0.38 * sm * wall * step(0.35, sr);
          c *= 0.86 * lerp(((float3)(1.0)), float3(1.0, 0.97, 0.92), 0.5 * (1.0 - smoothstep(2.0, 12.0, vGW.y)));
        }
        diffuseColor.rgb = c;
      }

	diffuseColor *= vColor;

	

	

	

	roughnessFactor = roughness;
        if ((int)(vGP + 0.5) == 2) roughnessFactor = 0.42 + 0.45 * gV;  else if ((int)(vGP + 0.5) == 5) roughnessFactor = 0.45; else if ((int)(vGP + 0.5) == 8) roughnessFactor = 0.42 + 0.4 * gV;

	metalnessFactor = metalness;
        if ((int)(vGP + 0.5) == 8) metalnessFactor = 0.55 * (1.0 - gV); else if ((int)(vGP + 0.5) == 2) metalnessFactor = 0.35 * (1.0 - gV);

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	
        {
          float2 dH = float2(ddx(gH) / max(length(ddx(vViewPosition)), 1e-4), ddy(gH) / max(length(ddy(vViewPosition)), 1e-4));
          dH = clamp(dH, ((float2)(-0.8)), ((float2)(0.8)));
          if (abs(dH.x) + abs(dH.y) > 1e-4) normal = gcPerturb(-vViewPosition, normal, dH, faceDirection);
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
G.aPart = U1.x;
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tGN, tGNSampler, tGWC, tGWCSampler, tGWH, tGWHSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tGN, tGNSampler, tGWC, tGWCSampler, tGWH, tGWHSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
