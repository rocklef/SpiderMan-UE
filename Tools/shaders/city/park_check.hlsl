Texture2D tCol; SamplerState tColSampler;
Texture2D tNoise; SamplerState tNoiseSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, Texture2D tCol, SamplerState tColSampler, Texture2D tNoise, SamplerState tNoiseSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D tCol, SamplerState tColSampler, Texture2D tNoise, SamplerState tNoiseSampler
#define TEXA tCol, tColSampler, tNoise, tNoiseSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
struct SB_city {
  float3 vWP;
  float4 uMd[11];
  float uMa[11];
  float4 uPw[5];
  float uPa[5];
  float4 uPh[5];
  float uPq[5];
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

void initG() { vWP = (float3)0; for (int zi_uMd = 0; zi_uMd < 11; zi_uMd++) uMd[zi_uMd] = (float4)0; for (int zi_uMa = 0; zi_uMa < 11; zi_uMa++) uMa[zi_uMa] = (float)0; for (int zi_uPw = 0; zi_uPw < 5; zi_uPw++) uPw[zi_uPw] = (float4)0; for (int zi_uPa = 0; zi_uPa < 5; zi_uPa++) uPa[zi_uPa] = (float)0; for (int zi_uPh = 0; zi_uPh < 5; zi_uPh++) uPh[zi_uPh] = (float4)0; for (int zi_uPq = 0; zi_uPq < 5; zi_uPq++) uPq[zi_uPq] = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; uMd[0] = float4(-65.52000000000001, -758.84, 100.0, 58.0); uMd[1] = float4(9.360000000000014, -1265.08, 95.0, 80.0); uMd[2] = float4(46.80000000000001, -1834.6000000000001, 110.0, 75.0); uMd[3] = float4(140.40000000000003, -727.2, 45.0, 32.0); uMd[4] = float4(-159.12, -885.4000000000001, 42.0, 30.0); uMd[5] = float4(159.12, -1138.52, 40.0, 36.0); uMd[6] = float4(-140.39999999999998, -1312.54, 38.0, 50.0); uMd[7] = float4(-117.0, -1708.04, 55.0, 36.0); uMd[8] = float4(149.76, -917.04, 34.0, 26.0); uMd[9] = float4(-93.6, -1992.8, 50.0, 34.0); uMd[10] = float4(149.76, -1644.76, 40.0, 50.0); uMa[0] = 0.1; uMa[1] = -0.15; uMa[2] = 0.2; uMa[3] = 0.5; uMa[4] = -0.4; uMa[5] = 0.3; uMa[6] = 0.2; uMa[7] = -0.3; uMa[8] = 0.0; uMa[9] = 0.1; uMa[10] = -0.2; uPw[0] = float4(150.0, -620.0, 51.80636926037326, 24.116758103966863); uPw[1] = float4(-62.0, -1030.0, 91.30767692845201, 44.07956817235615); uPw[2] = float4(40.0, -1150.0, 44.764381061225144, 13.429314318367544); uPw[3] = float4(0.0, -1515.0, 158.9259143568748, 112.18299836955869); uPw[4] = float4(140.0, -2080.0, 62.362112669352165, 30.338325082387538); uPa[0] = 0.35; uPa[1] = -0.22; uPa[2] = 0.04; uPa[3] = 0.05; uPa[4] = -0.15; uPh[0] = float4(0.16, 0.12, 0.0, 0.06); uPh[1] = float4(0.1, 0.24, 0.06, 0.13); uPh[2] = float4(0.06, 0.1, 0.0, 0.05); uPh[3] = float4(0.03, 0.04, 0.09, 0.02); uPh[4] = float4(0.12, 0.15, 0.0, 0.07); uPq[0] = 0.05; uPq[1] = 0.06; uPq[2] = 0.04; uPq[3] = 0.012; uPq[4] = 0.05; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.95; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float pondD(float2 p, float4 e, float a, float4 h, float wq) { 
        float2 d = p - e.xy; float c = cos(a), s = sin(a);
        float2 q = float2((d.x * c - d.y * s) / e.z, (d.x * s + d.y * c) / e.w);
        float t = atan2(q.y, q.x);
        float k = 1.0 + 0.08 * sin(t * 3.0 + e.x) + 0.05 * sin(t * 5.0 + e.y * 0.1)
          + h.x * sin(t * 2.0 + 0.7) + h.y * sin(t * 3.0 + 2.1) + h.z * cos(t * 4.0) + h.w * sin(t * 5.0 + 4.2)
          + wq * (sin(t * 7.0 + e.x * 0.05) + 0.7 * sin(t * 11.0 + e.y * 0.03) + 0.45 * sin(t * 17.0 + 1.9)); 
        return length(q) / k;
      }
float pkFld(float2 p, float f, float ph) { 
        return 0.5 + 0.5 * (0.55 * sin(p.x * f + ph) * cos(p.y * f * 0.83 - ph * 1.7) + 0.3 * sin((p.x * 0.6 - p.y * 0.8) * f * 2.1 + ph * 2.3) + 0.15 * sin((p.x * 0.9 + p.y * 0.4) * f * 4.3 + ph * 0.7)); }
float ellD(float2 p, float4 e, float a, float w1, float w2, float ph2) {
        float2 d = p - e.xy; float c = cos(a), s = sin(a);
        float2 q = float2((d.x * c - d.y * s) / e.z, (d.x * s + d.y * c) / e.w);
        float ang = atan2(q.y, q.x);
        return length(q) / (1.0 + w1 * sin(ang * 3.0 + e.x) + w2 * sin(ang * 5.0 + e.y * ph2));
      }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vWP = (float4(transformed,1.0)).xyz;


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	{
        float2 p = vWP.xz;
        float3 c = tCol.Sample(tColSampler, p / 6.0).rgb;
        float3 c2 = tCol.Sample(tColSampler, p.yx / 23.0).rgb;
        float3 nz = tNoise.Sample(tNoiseSampler, p / 140.0).rgb, nz2 = tNoise.Sample(tNoiseSampler, p / 37.0).rgb;
        c = lerp(c, c2, 0.4) * (0.78 + 0.4 * nz.r);
        c = lerp(c, ((float3)(dot(c, float3(0.3, 0.55, 0.15)))), 0.32) * float3(0.84, 0.84, 0.74); 
        
        float m = 9.0; for (int i = 0; i < 11; i++) m = min(m, ellD(p, uMd[i], uMa[i], 0.09, 0.06, 1.0));
        float grove = sin(p.x * 0.021 + 1.3) * cos(p.y * 0.017 - 0.7) + 0.6 * sin(p.x * 0.047 - p.y * 0.031 + 2.1) + 0.35 * sin(p.y * 0.083 + p.x * 0.012);
        grove = clamp(0.75 + grove * 0.45, 0.0, 1.0) * smoothstep(1.0, 1.3, m); 
        grove *= 1.0 - 0.8 * smoothstep(0.56, 0.7, pkFld(p, 1.0 / 55.0, 4.1)); 
        float3 floorC = lerp(float3(0.19, 0.18, 0.09), float3(0.26, 0.2, 0.11), nz2.g) * (0.8 + 0.25 * nz.b); 
        c = lerp(c, floorC, smoothstep(0.25, 0.65, grove) * 0.72);
        float meadow = 1.0 - smoothstep(0.92, 1.05, m);
        { 
          float dirSel = step(0.5, tNoise.Sample(tNoiseSampler, p / 900.0).g);
          float sf = frac(lerp(p.x, p.y, dirSel) / 6.5 + 0.1 * nz.r);
          float strp = smoothstep(0.42, 0.5, sf) * (1.0 - smoothstep(0.92, 1.0, sf)); 
          c = lerp(c, c * float3(1.1, 1.14, 1.0) * (0.88 + 0.22 * strp), meadow);
          float wear = smoothstep(0.6, 0.78, tNoise.Sample(tNoiseSampler, p / 29.0 + float2(0.33, 0.77)).r) * smoothstep(0.35, 0.65, nz2.b);
          c = lerp(c, float3(0.3, 0.26, 0.17) * (0.85 + 0.3 * nz2.g), wear * 0.55 * meadow); }
        
        
        {
          float3 q1 = tNoise.Sample(tNoiseSampler, p / 11.0 + float2(0.19, 0.53)).rgb, q2 = tNoise.Sample(tNoiseSampler, p / 3.3 + float2(0.61, 0.07)).rgb;
          float clover = smoothstep(0.55, 0.75, q1.r) * 0.5 + smoothstep(0.6, 0.8, q2.g) * 0.25;
          c = lerp(c, c * float3(0.8, 0.9, 0.78), clover * meadow);
          float dry = smoothstep(0.62, 0.8, q1.b) * smoothstep(0.4, 0.7, nz2.r);
          c = lerp(c, float3(0.34, 0.31, 0.2) * (0.8 + 0.3 * q2.r), dry * 0.45 * meadow);
          float trod = 1.0 - smoothstep(0.0, 1.2, abs(sin(p.x * 0.011 + p.y * 0.019 + 3.0 * nz.g) * 60.0));
          c = lerp(c, float3(0.3, 0.28, 0.2), trod * 0.35 * meadow * smoothstep(0.45, 0.6, nz.b));
          c *= 0.93 + 0.14 * q2.b;
        }
        
        c = lerp(c, float3(0.4, 0.28, 0.13), smoothstep(0.58, 0.82, nz.g) * 0.5 * (1.0 - meadow));
        
        float3 nzL = tNoise.Sample(tNoiseSampler, p / 420.0 + float2(0.37, 0.11)).rgb;
        c *= lerp(float3(0.86, 0.9, 0.84), float3(1.12, 1.04, 0.86), smoothstep(0.3, 0.75, nzL.r));
        c *= 0.85 + 0.3 * smoothstep(0.2, 0.8, nzL.b);
        
        float ro = tNoise.Sample(tNoiseSampler, p / 55.0 + float2(0.71, 0.29)).g * 0.7 + tNoise.Sample(tNoiseSampler, p / 17.0).b * 0.3;
        float rock = smoothstep(0.66, 0.7, ro) * smoothstep(0.95, 1.25, m) * 1.0;
        float3 rc = lerp(float3(0.3, 0.29, 0.27), float3(0.44, 0.42, 0.39), nz2.r) * (0.8 + 0.3 * tNoise.Sample(tNoiseSampler, p / 3.0).r);
        rc *= 1.0 - 0.45 * smoothstep(0.55, 0.62, frac((p.x * 0.8 + p.y * 0.6) / 2.3 + nz2.g)); 
        c = lerp(c, rc, rock * 0.9);
        
        for (int i = 1; i < 3; i++) {
          for (int k = 0; k < 4; k++) {
            if (i == 2 && (k == 1 || k == 2)) continue;                 
            float fk = float(i * 4 + k);
            float2 hp = uMd[i].xy + float2(float(k & 1) * 2.0 - 1.0, float(k >> 1) * 2.0 - 1.0) * uMd[i].zw * float2(0.55 + 0.08 * sin(fk * 2.3), 0.5 + 0.08 * cos(fk * 1.7));
            float2 dir = normalize(uMd[i].xy - hp);                      
            float ra = 0.35 * sin(fk * 3.1 + 0.4); dir = float2(dir.x * cos(ra) - dir.y * sin(ra), dir.x * sin(ra) + dir.y * cos(ra));
            float R = 22.0 + 5.0 * frac(fk * 0.618);
            float2 d = p - hp; float r = length(d), ca = dot(d, dir) / max(r, 1e-3);
            float fan = (1.0 - smoothstep(R, R + 1.5, r)) * smoothstep(0.66, 0.72, ca);
            float2 q = float2(dot(d, dir), dot(d, float2(-dir.y, dir.x)));  
            float2 qd = float2(q.x + q.y, q.x - q.y) * 0.7071;             
            float gs = R * 0.64;
            float grassSq = step(1.5, qd.x) * step(1.5, qd.y) * step(qd.x, gs) * step(qd.y, gs);
            float sand = max(fan * (1.0 - grassSq), 1.0 - smoothstep(2.5, 3.2, length(q - float2(R * 0.48, 0.0)))); 
            
            float bp = max(1.0 - smoothstep(0.8, 1.6, abs(qd.x - 1.0)), 1.0 - smoothstep(0.8, 1.6, abs(qd.y - 1.0))) * step(qd.x, gs + 2.0) * step(qd.y, gs + 2.0) * step(-1.0, min(qd.x, qd.y));
            float3 dirt = lerp(float3(0.38, 0.27, 0.18), float3(0.46, 0.34, 0.23), tNoise.Sample(tNoiseSampler, p / 4.0).r) * (0.8 + 0.25 * nz2.r); 
            dirt = lerp(dirt, float3(0.27, 0.2, 0.14), max(bp * fan, 1.0 - smoothstep(3.0, 4.5, r)) * 0.65);
            sand *= smoothstep(0.25, 0.6, tNoise.Sample(tNoiseSampler, p / 2.2).g + smoothstep(R - 3.0, R - 0.5, r) * -0.5 + 0.45);
            
            
            float lip = (1.0 - smoothstep(0.0, 0.9, abs(r - R - 0.4))) * smoothstep(0.64, 0.72, ca);
            float worn = (1.0 - smoothstep(R, R + 9.0, r)) * smoothstep(R - 0.5, R + 1.5, r) * smoothstep(0.55, 0.75, ca);
            c = lerp(c, c * float3(1.08, 1.03, 0.86), worn * 0.6);
            c *= 1.0 - 0.3 * lip;
            c = lerp(c, dirt, clamp(sand, 0.0, 1.0) * (0.78 + 0.16 * frac(fk * 0.37))); 
          }
        }
        
        float pd = 9.0; for (int i = 0; i < 5; i++) pd = min(pd, (pondD(p, uPw[i], uPa[i], uPh[i], uPq[i]) - 1.0) * max(uPw[i].z, uPw[i].w));
        float bank = 1.0 - smoothstep(1.0, 3.5 + 2.5 * nz2.b, pd);
        float3 mud = lerp(float3(0.2, 0.17, 0.13), float3(0.34, 0.32, 0.29), step(0.62, nz2.r)); 
        c = lerp(c * (1.0 - 0.35 * (1.0 - smoothstep(3.0, 9.0, pd))), mud, bank);
        
        float reed = (1.0 - smoothstep(4.0, 11.0 + 5.0 * nz.g, pd)) * smoothstep(1.5, 3.5, pd) * smoothstep(0.35, 0.6, nz2.b);
        c = lerp(c, float3(0.09, 0.1, 0.045) * (0.8 + 0.4 * nz2.g), reed * 0.85);
        
        { float rd = (pondD(p, uPw[3], uPa[3], uPh[3], uPq[3]) - 1.0) * max(uPw[3].z, uPw[3].w);
          float eg = 0.9 * (tNoise.Sample(tNoiseSampler, p / 7.0).r - 0.5);  
          float trk = smoothstep(4.2 + eg, 5.2 + eg, rd) * (1.0 - smoothstep(8.2 - eg, 9.2 - eg, rd));
          float3 cin = lerp(float3(0.31, 0.26, 0.21), float3(0.37, 0.31, 0.25), tNoise.Sample(tNoiseSampler, p / 1.7).g) * (0.82 + 0.26 * nz2.r); 
          cin *= 1.0 - 0.14 * (1.0 - smoothstep(0.3, 1.1, abs(rd - 6.7 + 0.4 * nz.g)));      
          cin = lerp(cin, float3(0.2, 0.18, 0.15), smoothstep(0.68, 0.8, tNoise.Sample(tNoiseSampler, p / 13.0 + float2(0.4, 0.1)).b) * 0.6); 
          c = lerp(c, cin, trk * 0.92);
          c = lerp(c, float3(0.1, 0.1, 0.09), (1.0 - smoothstep(0.2, 0.7, abs(rd - 3.6))) * 0.7); }
        diffuseColor.rgb = c;
      }

	

	

	

	

	roughnessFactor = roughness;

	metalnessFactor = metalness;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	
      {
        float2 p = vWP.xz; float e = 3.0;
        #define GH(q) (tNoise.Sample(tNoiseSampler, (q) / 160.0 + float2(0.27, 0.61)).g * 1.5 + tNoise.Sample(tNoiseSampler, (q) / 45.0 + float2(0.83, 0.13)).r * 0.6)
        float dx = (GH(p + float2(e, 0.0)) - GH(p - float2(e, 0.0))) / (2.0 * e), dz = (GH(p + float2(0.0, e)) - GH(p - float2(0.0, e))) / (2.0 * e);
        #undef GH
        float3 nW = normalize(float3(-dx * 6.0, 1.0, -dz * 6.0));
        normal = normalize(lerp(normal, (float4(nW, 0.0)).xyz, 0.85));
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

G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, tCol, tColSampler, tNoise, tNoiseSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, tCol, tColSampler, tNoise, tNoiseSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
