Texture2DArray tWallC; SamplerState tWallCSampler;
Texture2DArray tWallN; SamplerState tWallNSampler;
Texture2DArray tWallH; SamplerState tWallHSampler;
Texture2D tDetail; SamplerState tDetailSampler;
Texture2D tInterior; SamplerState tInteriorSampler;
Texture2D tSigns; SamplerState tSignsSampler;
Texture2D tNoise; SamplerState tNoiseSampler;
Texture2D tGM; SamplerState tGMSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, float2 U2, float2 U3, float2 U4, float2 U5, float2 U6, Texture2DArray tWallC, SamplerState tWallCSampler, Texture2DArray tWallN, SamplerState tWallNSampler, Texture2DArray tWallH, SamplerState tWallHSampler, Texture2D tDetail, SamplerState tDetailSampler, Texture2D tInterior, SamplerState tInteriorSampler, Texture2D tSigns, SamplerState tSignsSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tGM, SamplerState tGMSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2DArray tWallC, SamplerState tWallCSampler, Texture2DArray tWallN, SamplerState tWallNSampler, Texture2DArray tWallH, SamplerState tWallHSampler, Texture2D tDetail, SamplerState tDetailSampler, Texture2D tInterior, SamplerState tInteriorSampler, Texture2D tSigns, SamplerState tSignsSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tGM, SamplerState tGMSampler
#define TEXA tWallC, tWallCSampler, tWallN, tWallNSampler, tWallH, tWallHSampler, tDetail, tDetailSampler, tInterior, tInteriorSampler, tSigns, tSignsSampler, tNoise, tNoiseSampler, tGM, tGMSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
struct Surf { float3 alb; float rough; float metal; float3 n; float3 emis; };
struct SB_city {
  float4 aF;
  float4 aS;
  float4 aW;
  float4 aX;
  float3 aTint;
  float2 vFac;
  float4 vF;
  float4 vS;
  float4 vW;
  float4 vX;
  float3 vTint;
  float3 vWPos;
  float3 vWN;
  float uInteriorGain;
  float uShopGain;
  float uNightK;
  float uDnTime;
  float3 gVt;
  float gPar;
  float gDet;
  float2 gOff;
  float2 gDx;
  float2 gDy;
  float gLodI;
  float gGlass;
  float gF0;
  float gWeather;
  float3 gSpecTint;
  float gSash;
  float gSashV;
  float2 gWob;
  float4x4 uGMMat;
  float4 uGMPlane;
  float uGMOn;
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

void initG() { aF = (float4)0; aS = (float4)0; aW = (float4)0; aX = (float4)0; aTint = (float3)0; vFac = (float2)0; vF = (float4)0; vS = (float4)0; vW = (float4)0; vX = (float4)0; vTint = (float3)0; vWPos = (float3)0; vWN = (float3)0; uInteriorGain = (float)0; uShopGain = (float)0; uNightK = (float)0; uDnTime = (float)0; gVt = (float3)0; gPar = (float)0; gDet = (float)0; gOff = (float2)0; gDx = (float2)0; gDy = (float2)0; gLodI = (float)0; gGlass = (float)0; gF0 = (float)0; gWeather = (float)0; gSpecTint = (float3)0; gSash = (float)0; gSashV = (float)0; gWob = (float2)0; uGMMat = (float4x4)0; uGMPlane = (float4)0; uGMOn = (float)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; uInteriorGain = 0.5; uShopGain = 0.7; uNightK = 0.0; uDnTime = 0.0; gVt = float3(0.0, 0.0, 1.0); gPar = 0.0; gDet = 0.0; gOff = ((float2)(0.0)); gGlass = 0.0; gF0 = 0.04; gWeather = 0.0; gSpecTint = ((float3)(1.0)); gSash = 0.0; gSashV = 1.0; gWob = ((float2)(0.0)); uGMMat = float4x4(1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0); uGMPlane = float4(0.0, 1.0, 0.0, -1000000.0); uGMOn = 0.0; diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.8; metalness = 0.0; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float fh1(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }
float fh1b(float3 p) { return fh1(p.xy + p.z * 17.13); }
float layerScale(float L) {
  if (L > 12.5) return L < 13.5 ? 3.0 : (L < 14.5 ? 3.0 : 1.8); 
  return L < 2.5 ? 1.8  : (L < 3.5 ? 3.0 : (L < 4.5 ? 4.0 : (L < 5.5 ? 3.0 : (L < 6.5 ? 2.0 : (L < 7.5 ? 2.4 : (L < 8.5 ? 8.0 : (L < 9.5 ? 4.0 : (L < 10.5 ? 8.0 : (L < 11.5 ? 8.0 : 4.0)))))))));
}
float layerDepth(float L) { if (L > 12.5) return L < 13.5 ? 0.008 : (L < 14.5 ? 0.004 : 0.014);  return L < 2.5 ? 0.014 : (L < 3.5 ? 0.01 : (L < 4.5 ? 0.008 : (L < 7.5 ? 0.004 : (L < 8.5 ? 0.006 : (L < 9.5 ? 0.02 : (L < 10.5 ? 0.004 : (L < 11.5 ? 0.008 : 0.02))))))); }
Surf wallSurf(float2 uvm, float L, float3 tint, TEXP) {
  float s = layerScale(L);
  float2 uv = (uvm + gOff) / s;
  float2 dx = gDx / s, dy = gDy / s;
  
  
  
  
  float lsTone = 1.0; float3 lsHue = ((float3)(1.0));
  if (L > 2.5 && L < 3.5) {
    float vp = uv.y - 0.1455, fy = frac(vp);
    float ri = fy < 0.1694 ? 0.0 : (fy < 0.3398 ? 1.0 : (fy < 0.5097 ? 2.0 : (fy < 0.6797 ? 3.0 : (fy < 0.8301 ? 4.0 : 5.0))));
    float g = floor(vp) * 6.0 + ri;
    float2 bs = gOff * 3.17 + float2(g * 0.713, g * 1.37);
    uv.x += fh1(bs);
    float odd = gmod(ri, 2.0);
    float tx = uv.x - (odd > 0.5 ? 0.3174 : 0.6367);
    float bk = odd > 0.5 ? floor(tx) * 2.0 + step(0.6376, frac(tx)) : floor(tx);
    float h1 = fh1(bs + float2(bk * 0.917, 3.3)), h2 = fh1(bs + float2(5.1, bk * 1.31));
    lsTone = 0.86 + 0.2 * h1;
    lsHue = lerp(((float3)(1.0)), h2 > 0.5 ? float3(1.04, 1.0, 0.93) : float3(0.95, 0.97, 1.0), abs(h2 - 0.5) * 1.6);
  }
  
  float3 hao = tWallH.SampleGrad(tWallHSampler, float3(uv, L), dx, dy).rgb;
  if (gPar > 0.0) {
    float2 pv = gVt.xy / max(gVt.z, 0.35) * layerDepth(L) / s * gPar;
    float2 uv1 = uv + pv * (hao.r - 0.55);
    hao = tWallH.SampleGrad(tWallHSampler, float3(uv1, L), dx, dy).rgb;
    uv = uv + pv * (hao.r - 0.55);
  }
  
  
  float tpp = min(length(dx), length(dy)) * 1024.0; 
  float fl = smoothstep(3.0, 10.0, tpp);
  dx *= 1.0 + 0.3 * fl; dy *= 1.0 + 0.3 * fl;
  float3 c = tWallC.SampleGrad(tWallCSampler, float3(uv, L), dx, dy).rgb;
  float3 d = tWallN.SampleGrad(tWallNSampler, float3(uv, L), dx, dy).rgb;
  float3 cAvg = tWallC.SampleLevel(tWallCSampler, float3(0.5, 0.5, L), 10.0).rgb;
  c = lerp(c, cAvg, 0.15 * fl); 
  
  
  c = lerp(cAvg, c, 0.85);
  c = lerp(((float3)(dot(c, float3(0.2126, 0.7152, 0.0722)))), c, 0.82);
  c *= lsTone * lsHue; 
  
  
  
  
  if (L < 4.5 || L > 12.5 || (L > 6.5 && L < 7.5)) { 
    float2 wq = uvm + gOff * 13.0;
    float3 n1 = tNoise.SampleLevel(tNoiseSampler, wq / float2(17.0, 11.0), 0.0).rgb;
    float3 n2 = tNoise.SampleLevel(tNoiseSampler, wq / float2(2.3, 1.7) + 0.37, 0.0).rgb;
    float face = smoothstep(0.3, 0.62, hao.r);
    if (L < 2.5 || L > 14.5) {
      float bsel = frac(gOff.x * 7.13 + gOff.y * 3.1); 
      float pAmt = (L < 0.5 || L > 14.5 ? 1.0 : (L < 1.5 ? 0.6 : 0.4)) * step(bsel, 0.25); 
      float paint = smoothstep(0.76, 0.86, n1.r + 0.05 * (n2.g - 0.5)) * pAmt; 
      float3 pc = float3(0.68, 0.66, 0.62) * (0.88 + 0.16 * n2.b);
      c = lerp(c, lerp(pc, c, 0.3), paint * lerp(0.5, 1.0, face) * 0.42); 
      float rep = smoothstep(0.7, 0.76, n1.g + 0.15 * (n2.r - 0.5));
      c *= lerp(((float3)(1.0)), float3(1.02, 0.9, 0.86) * 0.86, rep * face);
      c *= 1.0 - 0.1 * smoothstep(0.55, 0.8, n1.b) * (1.0 - face * 0.5); 
    } else {
      float st = smoothstep(0.55, 0.85, n1.g * 0.8 + n2.r * 0.35);
      c *= 1.0 - 0.16 * st;
      c = lerp(c, c * float3(1.03, 1.0, 0.94), smoothstep(0.6, 0.8, n1.r) * 0.6);
    }
  }
  
  
  
  bool brickL = L < 2.5 || L > 14.5 || (L > 6.5 && L < 7.5);
  bool masonL = L < 4.5 || L > 5.5 && L < 8.0 || L > 12.5;
  if (brickL) c *= lerp(lerp(0.62, 0.8, fl), 1.0, smoothstep(0.28, 0.55, hao.r));
  float rbk = tNoise.SampleLevel(tNoiseSampler, uv * float2(9.0, 22.0) + 0.3, 0.0).g; 
  Surf o = (Surf)0; o.alb = c * tint * lerp(1.0, hao.g, 0.7 * (1.0 - 0.3 * fl)); o.rough = min(1.0, d.b + 0.12 * fl); o.metal = (L > 4.5 && L < 5.5) ? 0.6 : 0.0;
  if (masonL) o.rough = clamp(max(o.rough, 0.74) + 0.18 * (rbk - 0.5), 0.6, 1.0);
  float2 nxy = (d.rg * 2.0 - 1.0) * (1.0 - 0.5 * fl) * (masonL ? 1.0 + 0.7 * (1.0 - fl) : 1.0); 
  if (gDet > 0.0) { 
    float2 dn = tDetail.SampleGrad(tDetailSampler, uvm * 2.0, gDx * 2.0, gDy * 2.0).rg * 2.0 - 1.0;
    nxy += dn * gDet * (L > 4.5 && L < 7.5 ? 0.25 : 0.6);
  }
  o.n = normalize(float3(nxy, sqrt(max(0.0, 1.0 - dot(nxy, nxy)))));
  o.emis = ((float3)(0.0));
  gWeather = hao.b;
  return o;
}
float grimeDecal(float2 q, float2 g, float id, TEXP) {
  if (q.x <= 0.0 || q.x >= 1.0 || q.y <= 0.0 || q.y >= 1.0) return 0.0;
  float col = gmod(id, 8.0), ch = floor(id / 8.0);
  float2 k = float2(g.x / 8.0, -g.y);
  float3 m = tWallH.SampleGrad(tWallHSampler, float3((col + clamp(q.x, 0.02, 0.98)) / 8.0, 1.0 - q.y, 16.0), gDx * k, gDy * k).rgb;
  return ch < 0.5 ? m.r : (ch < 1.5 ? m.g : m.b);
}
float boxAA(float x, float a, float b, float w) { w *= 1.2; return clamp((min(b, x + 0.5 * w) - max(a, x - 0.5 * w)) / w, 0.0, 1.0); }
float pInt(float x, float p, float a, float b) { float k = floor(x / p); return k * (b - a) + clamp(x - k * p - a, 0.0, b - a); }
float pbox(float x, float p, float a, float b, float w) { w = max(w, 1e-4); return clamp((pInt(x + 0.5 * w, p, a, b) - pInt(x - 0.5 * w, p, a, b)) / w, 0.0, 1.0); }
float3 interior(float2 p, float3 dir, float rw, float rh, float rd, float tile, float lit, float shop, TEXP) {
  float3 invd = 1.0 / dir;
  float tx = dir.x > 0.0 ? (rw - p.x) * invd.x : -p.x * invd.x;
  float ty = dir.y > 0.0 ? (rh - p.y) * invd.y : -p.y * invd.y;
  float tz = -rd * invd.z;
  float t = min(min(tx, ty), tz);
  float3 h = float3(p, 0.0) + dir * t;
  float depth = clamp(-h.z / rd, 0.0, 1.0);
  float2 tileUV = float2(gmod(tile, 4.0), floor(tile / 4.0));
  float3 col = (float3)0;
  if (t == tz) {
    float2 q = float2(h.x / rw, h.y / rh);
    q = clamp(q, 0.01, 0.99);
    col = tInterior.SampleLevel(tInteriorSampler, float2((tileUV.x + q.x) / 4.0, 1.0 - (tileUV.y + 1.0 - q.y) / 4.0), gLodI).rgb;
  } else if (t == ty) {
    if (dir.y > 0.0) { 
      float2 c = float2(h.x / rw, -h.z / rd);
      float panel = step(abs(c.x - 0.5), 0.22) * step(abs(frac(c.y * 2.0) - 0.5), 0.18);
      
      float pe = smoothstep(0.26, 0.2, abs(c.x - 0.5)) * smoothstep(0.22, 0.15, abs(frac(c.y * 2.0) - 0.5));
      col = float3(0.72, 0.72, 0.7) * (0.75 + 0.25 * lit) + pe * lit * float3(0.55, 0.53, 0.48) * (1.0 + shop) * (1.0 - 0.6 * c.y);
    } else { 
      col = shop > 0.5 ? float3(0.55, 0.52, 0.48) : (tile < 5.5 ? float3(0.23, 0.24, 0.26) : float3(0.36, 0.25, 0.17));
    }
  } else {
    col = tInterior.SampleLevel(tInteriorSampler, float2((tileUV.x + 0.5) / 4.0, 1.0 - (tileUV.y + 0.6) / 4.0), 7.0).rgb * (dir.x > 0.0 ? 0.8 : 0.7);
    col *= lerp(0.7, 1.0, clamp(h.y / rh, 0.0, 1.0));
  }
  col *= lerp(1.0, 0.55, depth);
  return col * lerp(0.55, 1.0, lit);
}
Surf facade(TEXP) {
  float3 N = normalize(vWN);
  gDx = ddx(vFac); gDy = ddy(vFac);
  Surf o = (Surf)0;
  float roofL = 8.0;
  float Lw = gmod(vS.x, 16.0);
  float Lb = gmod(floor(vS.x / 16.0 + 0.01), 16.0);
  float tierY = floor(vS.x / 256.0 + 0.001); 
  float style = vS.w + 0.01;
  float seed = vS.y;
  float3 tint = vTint;
  
  
  
  float LwT = Lw;
  {
    float vq = frac(seed * 9.271 + 0.137);
    if (Lw < 0.5 && vq < 0.45) LwT = 15.0;
    else if ((Lw > 2.5 && Lw < 3.5 && vTint.r - vTint.b > 0.18 && vq < 0.8) || (Lw > 1.5 && Lw < 2.5 && vq < 0.18)) LwT = 13.0;
    else if (((Lw > 3.5 && Lw < 4.5) || (Lw > 6.5 && Lw < 7.5)) && vW.y - vW.z < 30.0 && vq < 0.4) LwT = 14.0;
    
    
    else if (Lw > 1.5 && Lw < 2.5 && vq >= 0.18 && vq < 0.36) LwT = 1.0;
    else if (Lw > 1.5 && Lw < 2.5 && vq >= 0.36 && vq < 0.5) LwT = 15.0;
  }
  
  float3 nz = tNoise.SampleLevel(tNoiseSampler, vWPos.xz / 180.0 + vWPos.y / 300.0, 0.0).rgb;
  float3 nz2 = tNoise.SampleLevel(tNoiseSampler, vWPos.xz / 23.0 + vWPos.y / 41.0 + 0.5, 0.0).rgb; 
  float camD = length(cameraPosition - vWPos);
  gPar = 1.0 - smoothstep(12.0, 35.0, camD);
  gDet = 1.0 - smoothstep(6.0, 22.0, camD);
  gOff = float2(frac(seed * 0.618), frac(seed * 0.377)) * 8.0; 
  float3 V = normalize(cameraPosition - vWPos);
  if (N.y > 0.5) {
    gVt = float3(V.x, -V.z, V.y);
    float3 rt = tint * (0.8 + 0.4 * nz.r) * (0.9 + 0.2 * nz2.g);
    
    
    
    {
      float rq = frac(seed * 7.13 + 0.41);
      if (Lw > 9.5 && Lw < 10.5) {
        if (rq < 0.3) { Lw = 8.0; rt *= 1.3; }
        else if (rq < 0.52) { Lw = 9.0; rt *= float3(1.08, 0.98, 0.86); }
        else if (rq < 0.64) { Lw = 11.0; rt *= float3(1.02, 0.93, 0.84); }
        else rt *= 0.66 * float3(1.0, 0.97, 0.93);
      } else if (Lw > 4.5 && Lw < 5.5) { Lw = 8.0; rt = float3(1.25, 1.24, 1.2) * (0.9 + 0.2 * nz2.g); }
    }
    o = wallSurf(vFac, Lw, rt, TEXA);
    
    if (Lw > 7.5) { o.alb *= 1.0 - 0.25 * smoothstep(0.55, 0.85, nz2.b); o.rough = lerp(o.rough, 0.55, smoothstep(0.6, 0.9, nz2.b) * gWeather); }
    if (Lw > 7.5 && gDet > 0.0) { 
      float sc = layerScale(Lw) / 3.7;
      float2x2 R = float2x2(0.8, -0.6, 0.6, 0.8);
      float3 dcol = tWallC.SampleGrad(tWallCSampler, float3(mul(vFac, R) / sc + 0.31, Lw), mul(gDx, R) / sc, mul(gDy, R) / sc).rgb;
      float la = dot(tWallC.SampleLevel(tWallCSampler, float3(0.5, 0.5, Lw), 10.0).rgb, ((float3)(0.333)));
      o.alb *= lerp(1.0, clamp(dot(dcol, ((float3)(0.333))) / max(la, 0.02), 0.6, 1.5), 0.45 * gDet);
    }
    
    
    
    
    if (Lw > 7.5 && Lw < 11.5) {
      float2 rp = vFac + gOff * 7.0;
      float fw = max(length(gDx), length(gDy)) + 1e-4;
      bool rot = frac(seed * 3.71) > 0.5;
      float2 sp = rot ? rp.yx : rp;
      if (Lw < 8.5 || (Lw > 9.5 && Lw < 10.5)) {
        float sw = 0.95, si = floor(sp.y / sw), sf = sp.y - si * sw;
        float lap = pbox(sp.y, sw, 0.0, 0.05, fw) ;
        float bleed = pbox(sp.y, sw, 0.05, 0.13, fw);
        float endL = 9.0 + 3.0 * fh1(float2(si, seed)), ex = sp.x + fh1(float2(seed, si)) * endL;
        float endLap = pbox(ex, endL, 0.0, 0.06, fw) * boxAA(sf, 0.05, sw, fw);
        float stripT = 0.94 + 0.12 * fh1(float2(si, floor(ex / endL) + seed));
        float fade = 1.0 - smoothstep(0.06, 0.25, fw); 
        o.alb *= lerp(1.0, stripT, fade);
        o.alb *= 1.0 - (Lw < 8.5 ? 0.3 : 0.2) * max(lap, endLap) * fade;
        o.alb *= 1.0 + (Lw < 8.5 ? 0.12 : -0.06) * bleed * fade;
        o.rough = lerp(o.rough, 0.45, lap * fade * 0.6);
      }
      
      float2 cg = float2(6.0, 7.0), ci = floor(rp / cg), cf = rp - ci * cg;
      float h1 = fh1(ci + seed * 0.13), h2 = frac(h1 * 71.3 + 0.2), h3 = frac(h1 * 13.7 + 0.6);
      if (h1 < 0.36) {
        float2 hs = float2(0.25 + 1.0 * h2, 0.25 + 0.9 * h3), cc = float2(1.3 + 3.4 * h3, 1.3 + 4.4 * h2);
        float2 dq = abs(cf - cc) - hs;
        float dd = max(dq.x, dq.y) + 0.12 * (nz2.r - 0.5);
        float inT = 1.0 - smoothstep(-fw, fw, dd);
        o.alb = lerp(o.alb, float3(0.055, 0.052, 0.05) * (0.8 + 0.4 * nz2.g), inT * 0.85);
        o.rough = lerp(o.rough, 0.32, inT);
      }
      
      float2 dg = float2(12.0, 11.0), di = floor(rp / dg), df = rp - di * dg;
      float2 dc = float2(3.0, 3.0) + float2(fh1(di + 7.1), fh1(di + 3.3)) * float2(6.0, 5.0);
      float dr = length(df - dc);
      float silt = 1.0 - smoothstep(0.15, 1.1 + 0.4 * nz2.b, dr);
      o.alb *= 1.0 - 0.3 * silt;
      o.alb = lerp(o.alb, ((float3)(0.03)), 1.0 - smoothstep(0.13 - fw, 0.13 + fw, dr));
      o.rough = lerp(o.rough, 0.4, silt * 0.7);
      
      float pn = tNoise.SampleLevel(tNoiseSampler, rp / 9.0 + 0.71, 0.0).g * 0.7 + nz2.b * 0.3;
      float pond = smoothstep(0.62, 0.7, pn);
      float tide = (1.0 - smoothstep(0.0, 0.012 + fw * 0.05, abs(pn - 0.62))) * (1.0 - smoothstep(0.1, 0.4, fw));
      o.alb *= (1.0 - 0.18 * pond) * (1.0 + 0.25 * tide);
      o.rough = lerp(o.rough, 0.5, pond * 0.5);
    }
    return o;
  }
  if (N.y < -0.5) { o = wallSurf(vFac, LwT, tint * 0.6, TEXA); return o; } 
  float3 T = normalize(cross(float3(0.0, 1.0, 0.0), N));
  float3 Vt = float3(dot(V, T), V.y, max(dot(V, N), 0.06));
  gVt = float3(Vt.x, Vt.y, dot(V, N));
  float3 dirIn = float3(-Vt.x, -Vt.y, -Vt.z);
  float u = vFac.x;
  float y = vFac.y - vW.z;
  float faceW = vW.x;
  float topY = vW.y - vW.z;
  float aw = max(fwidth(u), 1e-4);
  float ah = max(fwidth(vFac.y), 1e-4);
  gLodI = clamp(log2(max(aw, ah) * 512.0 / max(vF.y, 2.0)) + 0.5, 0.0, 9.0);
  float gHs = vS.z;
  float gH = abs(gHs);
  
  
  
  float bv = frac(seed * 13.73 + 0.29), bh = frac(seed * 5.91 + 0.61) * 2.0 - 1.0;
  float3 bTone = (0.91 + 0.18 * bv) * float3(1.0 + 0.045 * bh, 1.0 + 0.008 * bh, 1.0 - 0.05 * bh);
  
  
  bool brickW = LwT < 2.5 || LwT > 14.5 || (LwT > 6.5 && LwT < 7.5);
  if (brickW) {
    float pq = frac(seed * 17.31 + 0.53);
    float3 bCast = pq < 0.2 ? float3(0.9, 0.9, 0.92) : (pq < 0.4 ? float3(1.04, 0.95, 0.84) : (pq < 0.55 ? float3(1.08, 0.9, 0.8) : (pq < 0.7 ? float3(0.96, 0.97, 0.98) * 0.92 : ((float3)(1.0)))));
    bTone *= bCast * (0.95 - 0.13 * frac(seed * 29.7));
  } else if (LwT < 4.5 || LwT > 12.5) bTone *= 0.93 - 0.08 * frac(seed * 29.7);
  o = wallSurf(float2(u, vFac.y), LwT, tint * bTone * (0.88 + 0.24 * nz.g) * (0.93 + 0.14 * nz2.r) * (1.0 - 0.14 * smoothstep(0.5, 0.85, nz.b)), TEXA);
  
  o.alb *= lerp(0.72, 1.0, smoothstep(0.0, 2.5, y));
  if (style < 1.5 || style > 2.5) {
    
    
    
    
    float3 wn = tNoise.SampleGrad(tNoiseSampler, float2(u * 0.08 + seed * 0.71, y * 0.05), gDx * float2(0.08, 0.0), gDy * float2(0.0, 0.05)).rgb;
    float gTop = 4.0 + 8.0 * frac(seed * 3.77) + 3.0 * (wn.r - 0.5);
    float sg = (1.0 - smoothstep(0.0, gTop, y)) * (0.6 + 0.4 * wn.g);
    float3 sootC = float3(0.34, 0.32, 0.3);
    o.alb = lerp(o.alb, o.alb * sootC * 1.5, 0.55 * sg);
    float colN = tNoise.SampleGrad(tNoiseSampler, float2(u * 0.55 + seed * 1.3, 0.37), gDx * float2(0.55, 0.0), gDy * float2(0.55, 0.0)).b;
    float runL = 3.0 + 11.0 * colN;
    float dTop = topY - y;
    float stain = smoothstep(0.45, 0.75, colN) * (1.0 - smoothstep(0.0, runL, dTop)) * (0.65 + 0.35 * wn.b);
    float3 stC = lerp(float3(0.5, 0.48, 0.46), float3(0.46, 0.5, 0.45), step(0.7, frac(seed * 5.5)));
    o.alb = lerp(o.alb, o.alb * stC, stain * 0.8);
    o.rough = lerp(o.rough, 0.55, stain * 0.5);
    float sootAmt = frac(seed * 41.3); sootAmt = sootAmt * sootAmt;
    float3 sn = tNoise.SampleGrad(tNoiseSampler, float2(u, y) * 0.035 + seed * 0.19, gDx * 0.035, gDy * 0.035).rgb;
    float corner = 1.0 - smoothstep(0.0, 3.0, min(u, faceW - u));
    float soot = smoothstep(0.45, 0.8, sn.r + 0.25 * corner + 0.2 * smoothstep(0.3, 1.0, y / max(topY, 1.0))) * (0.3 + 0.7 * sootAmt);
    o.alb *= 1.0 - 0.24 * soot; 
  }
  if (style < 1.5 || style > 2.5) { 
    float gs = 2.6, gi = floor(u / gs), gr = fh1(float2(gi + seed * 1.7, seed * 5.3));
    float gSp = grimeDecal(float2(u / gs - gi, y / (0.9 + 1.6 * gr)), float2(1.0 / gs, 1.0 / (0.9 + 1.6 * gr)), floor(gr * 24.0), TEXA);
    o.alb *= 1.0 - 0.3 * gSp;
    float gLen = 3.0 + 10.0 * frac(gr * 7.3);
    float gCo = grimeDecal(float2(u / gs - gi, (topY - 0.2 - y) / gLen), float2(1.0 / gs, 1.0 / gLen), floor(frac(gr * 3.7) * 24.0), TEXA);
    o.alb *= 1.0 - 0.34 * gCo * step(0.3, frac(gr * 11.1));
  }
  float drip = (1.0 - smoothstep(0.0, 3.0, topY - y)) * (0.5 + 0.5 * tNoise.SampleGrad(tNoiseSampler, float2(u * 0.35, 0.3 * seed), gDx * float2(0.35, 0.0), gDy * float2(0.35, 0.0)).g);
  o.alb *= 1.0 - 0.22 * drip;
  o.rough = clamp(o.rough - 0.08 * gWeather, 0.05, 1.0);
  
  
  if (style < 1.5 || style > 2.5) {
    float2 sq = float2(u * 0.0045 + seed * 0.37, vFac.y * 0.0009);
    float stk = tNoise.SampleGrad(tNoiseSampler, sq, gDx * float2(0.0045, 0.0009), gDy * float2(0.0045, 0.0009)).g;
    float stk2 = tNoise.SampleGrad(tNoiseSampler, sq * float2(3.1, 1.3) + 0.21, gDx * float2(0.014, 0.0012), gDy * float2(0.014, 0.0012)).b;
    float under = 0.45 + 0.55 * (1.0 - smoothstep(0.0, 26.0, topY - y));
    o.alb *= 1.0 - (0.2 * smoothstep(0.52, 0.8, stk) + 0.1 * smoothstep(0.55, 0.85, stk2)) * under;
    o.alb *= lerp(0.86, 1.04, smoothstep(0.0, 70.0, y)) ;
    
    
    if (topY > 40.0) {
      float2 gq9 = float2(u * 0.19 + seed * 0.53, vFac.y * 0.006);
      float2 gd9 = float2(0.19, 0.006);
      float g1 = tNoise.SampleGrad(tNoiseSampler, gq9, gDx * gd9, gDy * gd9).r;
      float g2 = tNoise.SampleGrad(tNoiseSampler, gq9 * float2(2.3, 0.6) + 0.37, gDx * gd9 * float2(2.3, 0.6), gDy * gd9 * float2(2.3, 0.6)).g;
      float under2 = 0.35 + 0.65 * (1.0 - smoothstep(0.0, 45.0, topY - y));
      o.alb *= 1.0 - 0.2 * smoothstep(0.42, 0.78, 0.6 * g1 + 0.4 * g2) * under2;
      o.alb *= 1.0 - 0.14 * (1.0 - smoothstep(0.0, 5.0, topY - y));
    }
  }
  if (style > 5.5) { 
    float h = max(topY, 1.0);
    float ex = (u - 0.5 * faceW) / (0.5 * faceW), ey = (y + 0.3 * h) / (1.25 * h);
    float e = length(float2(ex, ey)), fw = fwidth(e) + 1e-4;
    float ray = frac(atan2(max(ey, 0.0), ex) / 3.14159265 * 9.0);
    float band = smoothstep(0.6 - fw, 0.6 + fw, e) * (1.0 - smoothstep(0.98 - fw, 0.98 + fw, e));
    float tw = clamp((0.95 - e) / 0.32, 0.0, 1.0) * 0.75;
    float tri = band * (1.0 - smoothstep(tw - 0.06, tw + 0.06, abs(ray - 0.5) * 2.0)) * smoothstep(0.62, 0.66, e);
    float rim = 1.0 - smoothstep(0.0, 2.5 * fw, abs(e - 0.99));
    Surf s = o;
    
    float3 ss = float3(0.56, 0.575, 0.6) * (0.9 + 0.2 * nz2.r);
    s.alb = ss * lerp(0.82, 1.1, band) * (1.0 - 0.35 * rim); s.metal = 0.95; s.rough = 0.2 + 0.1 * nz2.g;
    s.alb = lerp(s.alb, float3(0.03, 0.034, 0.04), tri); s.rough = lerp(s.rough, 0.08, tri); s.metal = lerp(s.metal, 0.0, tri);
    s.emis = ((float3)(0.0));
    s.n = normalize(float3(0.0, 0.3 * band - 0.4 * rim, 1.0));
    s.emis = ((float3)(0.0)); gGlass = tri; gF0 = 0.1;
    return s;
  }
  if (style > 4.5) { 
    
    float r1 = frac(seed * 3.713), r2 = frac(seed * 7.137), r3 = frac(seed * 11.31);
    float Lp = r3 < 0.3 ? 0.0 : (r3 < 0.6 ? 15.0 : 1.0); 
    o = wallSurf(float2(u, vFac.y), Lp, float3(0.9, 0.88, 0.86) * (0.86 + 0.28 * nz.g) * (0.92 + 0.16 * nz2.r), TEXA);
    float3 st = tNoise.SampleGrad(tNoiseSampler, float2(u * 0.23 + seed, vFac.y * 0.021), gDx * float2(0.23, 0.0), gDy * float2(0.0, 0.021)).rgb;
    o.alb *= 1.0 - 0.28 * smoothstep(0.5, 0.85, st.g) * (0.4 + 0.6 * (1.0 - smoothstep(0.0, 30.0, topY - y)));   
    { 
      float gs = 3.5, gi = floor(u / gs), gr = fh1(float2(gi + seed * 2.9, seed * 1.9)), gL = 4.0 + 12.0 * gr;
      o.alb *= 1.0 - 0.4 * grimeDecal(float2(u / gs - gi, (topY - 0.3 - y) / gL), float2(1.0 / gs, 1.0 / gL), floor(frac(gr * 5.3) * 24.0), TEXA) * step(0.25, frac(gr * 9.7));
    }
    o.alb *= lerp(0.72, 1.0, smoothstep(0.0, 3.0, y));                                                              
    if (r1 < 0.6 && topY > 14.0) { 
      float hN = 5.0 + r2 * min(topY - 9.0, 18.0);
      float stepU = faceW * (0.35 + 0.3 * r3);
      float hL = u < stepU ? hN : hN - 2.5 - 2.0 * r1;
      float parge = boxAA(y, -1.0, hL, ah) * boxAA(u, 0.4, faceW - 0.4, aw);
      float3 pc = float3(0.56, 0.54, 0.5) * (0.8 + 0.35 * st.b) * (0.85 + 0.2 * nz2.g);
      float flash = boxAA(y, hL - 0.08, hL + 0.05, ah) * boxAA(u, 0.4, faceW - 0.4, aw);
      o.alb = lerp(o.alb, pc, parge * (0.75 + 0.25 * st.r)); o.rough = lerp(o.rough, 0.92, parge);
      o.n = normalize(lerp(o.n, float3(0.0, 0.0, 1.0), parge * 0.8));
      o.alb = lerp(o.alb, float3(0.08, 0.08, 0.085), flash); o.metal = lerp(o.metal, 0.4, flash);
    }
    if (r2 > 0.5 && faceW > 9.0 && topY > 16.0) { 
      float y1 = topY - 2.0 - 2.0 * r1, u0 = faceW * 0.12, u1 = faceW * 0.88, y0 = y1 - min(min(8.0, (topY - 6.0) * 0.35), (u1 - u0) * 0.25); 
      float inS = boxAA(u, u0, u1, aw) * boxAA(y, y0, y1, ah);
      if (inS > 0.0) {
        float2 suv = float2((u - u0) / (u1 - u0), (y - y0) / (y1 - y0));
        float row = floor(r3 * 16.0), col = floor(r1 * 4.0); 
        float2 suv2 = float2((col + clamp(suv.x, 0.01, 0.99)) / 4.0, 1.0 - (row + 1.0 - clamp(suv.y, 0.04, 0.96)) / 16.0);
        float3 sc = tSigns.SampleGrad(tSignsSampler, suv2, gDx / (u1 - u0) / 4.0, gDy / (y1 - y0) / 16.0).rgb;
        float3 bd = tSigns.SampleGrad(tSignsSampler, suv2, float2(0.06, 0.0), float2(0.0, 0.03)).rgb; 
        float lum = dot(sc, float3(0.3, 0.55, 0.15)), let = smoothstep(0.1, 0.24, abs(lum - dot(bd, float3(0.3, 0.55, 0.15))));
        float3 paint = lerp(float3(0.2, 0.19, 0.2), float3(0.74, 0.68, 0.55), let); 
        float wear = smoothstep(0.25, 0.75, st.r + 0.3 * nz2.b) * (1.0 - 0.6 * (1.0 - smoothstep(0.0, 0.3, frac(vFac.y / 0.075)))); 
        o.alb = lerp(o.alb, paint * (0.9 + 0.2 * nz.g), inS * lerp(0.12, 0.5, let) * wear);
      }
    }
    
    
    if (r1 > 0.3 && topY > 22.0 && faceW > 8.0) {
      float pfh = 3.2, pfl = floor(y / pfh), pfy = y - pfl * pfh;
      float nC = faceW > 24.0 ? 4.0 : (faceW > 14.0 ? 3.0 : 2.0), cwid = faceW / nC;
      float ci = floor(u / cwid), cu = u - (ci + 0.5) * cwid;
      float hMin = 8.0 + 10.0 * r2;
      float colOn = step(0.28, frac(sin(ci * 12.9 + seed * 3.1) * 437.5)) * step(hMin, y) * step(y, topY - 2.5);
      float wm = boxAA(cu, -0.55, 0.55, aw) * boxAA(pfy, 0.9, 2.5, ah) * colOn;
      float brk = step(0.8, frac(sin(ci * 7.1 + pfl * 3.7 + seed) * 911.3));             
      float sillM = boxAA(cu, -0.7, 0.7, aw) * boxAA(pfy, 0.75, 0.9, ah) * colOn;
      float3 wc = lerp(float3(0.035, 0.04, 0.045) * (0.8 + 0.5 * frac(pfl * 0.37 + ci)), o.alb * 0.8, brk);
      o.alb = lerp(o.alb, wc, wm); o.rough = lerp(o.rough, lerp(0.2, o.rough, brk), wm); o.metal = lerp(o.metal, 0.0, wm);
      o.alb = lerp(o.alb, float3(0.62, 0.6, 0.55) * (0.85 + 0.2 * nz2.r), sillM); o.n = normalize(lerp(o.n, float3(0.0, 0.6, 1.0), sillM));
    }
    return o;
  }
  if (style < 0.5) return o;

  bool curtain = abs(style - 2.0) < 0.5;
  bool ribbon = abs(style - 3.0) < 0.5;
  bool deco = abs(style - 4.0) < 0.5;

  
  if (y < gH && gHs > 0.0) {
    float nb2 = max(1.0, floor(faceW / 6.5 + 0.5));
    float bw2 = faceW / nb2;
    float bi2 = floor(u / bw2);
    float fx2 = u - bi2 * bw2;
    float rnd = fh1(float2(bi2 + seed * 13.1, seed * 7.7 + faceW));
    Surf base = wallSurf(float2(u, vFac.y), Lb, Lb > 5.5 && Lb < 6.5 ? ((float3)(1.0)) : tint * 0.0 + ((float3)(1.0)), TEXA);
    float pier = 0.35;
    float signY0 = gH - 1.55, signY1 = gH - 0.55;
    float inner = boxAA(fx2, pier, bw2 - pier, aw);
    o = base;
    if (inner <= 0.0) return o;
    Surf s = (Surf)0;
    float glassY0 = 0.55;
    if (y > signY1) { 
      s = base; s.alb *= 1.12; s.n = float3(0.0, 0.45, 0.9);
    } else if (y > signY0) { 
      float row = floor(fh1(float2(rnd * 91.0, seed)) * 16.0);
      float2 suv = float2((fx2 - pier) / (bw2 - 2.0 * pier), (y - signY0) / (signY1 - signY0));
      float3 sc = tSigns.SampleLevel(tSignsSampler, float2(suv.x, 1.0 - (row + 1.0 - suv.y) / 16.0), clamp(log2(max(aw * 1024.0 / (bw2 - 2.0 * pier), ah * 128.0 / 1.0)), 0.0, 9.0)).rgb;
      s.alb = sc; s.rough = 0.45; s.metal = 0.0; s.n = float3(0.0, 0.0, 1.0); s.emis = sc * 0.25 * uShopGain;
      if (rnd > 0.8) { s = base; s.alb *= 0.8; } 
    } else if (y < glassY0) { 
      s = base; s.alb *= 0.55; s.rough = 0.4;
    } else {
      float shutter = step(0.78, rnd);
      float gx = fx2 - pier, gw = bw2 - 2.0 * pier;
      if (shutter > 0.5 && y > signY0 - 0.24) { 
        float lip = boxAA(y, signY0 - 0.24, signY0 - 0.2, ah);
        s.alb = float3(0.3, 0.31, 0.32) * (0.85 + 0.15 * nz.b) * (1.0 - 0.35 * lip); s.rough = 0.45; s.metal = 0.6;
        s.n = normalize(float3(0.0, 0.35 * (1.0 - lip) - 0.6 * lip, 1.0)); s.emis = ((float3)(0.0));
      } else if (shutter > 0.5) {
        
        
        float P = 0.075, sy = y / P, fs = frac(sy);
        float amp = 1.0 - smoothstep(0.012, 0.03, ah);
        float slope = cos(fs * 6.2831) * amp;                               
        float groove = (1.0 - boxAA(fs, 0.08, 0.92, ah / P)) * amp;           
        float rail = boxAA(y, glassY0 - 0.02, glassY0 + 0.1, ah);
        float3 sc = float3(0.58, 0.59, 0.6) * (0.85 + 0.15 * nz.b) * (1.0 - 0.45 * groove) * lerp(0.6, 1.0, smoothstep(0.0, 1.2, y));
        float graf = smoothstep(0.58, 0.66, tNoise.SampleGrad(tNoiseSampler, float2(u, y) / 3.0 + seed, gDx / 3.0, gDy / 3.0).g) * step(y, 2.2);
        sc = lerp(sc, float3(0.25 + 0.5 * rnd, 0.2, 0.6 - 0.4 * rnd), graf * 0.7);
        sc = lerp(sc, float3(0.2, 0.21, 0.22), rail);
        s.alb = sc; s.rough = 0.5 + 0.2 * groove; s.metal = 0.5 * (1.0 - graf); s.n = normalize(float3(0.0, slope * 0.45, 1.0)); s.emis = ((float3)(0.0));
      } else {
        
        float d = 0.18;
        float2 gp = float2(gx, y) + float2(-Vt.x, -Vt.y) / Vt.z * d;
        float inG = boxAA(gp.x, 0.0, gw, aw) * boxAA(gp.y, glassY0, signY0, ah);
        float nm = max(1.0, floor(gw / 1.8 + 0.5)); float mw = gw / nm;
        float mx = gmod(gp.x, mw);
        float mull = max(1.0 - boxAA(mx, 0.05, mw - 0.05, aw), 1.0 - boxAA(gp.y, glassY0 + 0.06, signY0 - 0.06, ah));
        mull = max(mull, 1.0 - boxAA(abs(gp.y - (signY0 - 0.9)), 0.04, 9.0, ah));
        float door = step(rnd, 0.5) * boxAA(gp.x, 0.4, 1.5, aw) * step(gp.y, 2.6);
        float3 room = interior(float2(gmod(gp.x, mw), gp.y - glassY0), dirIn, mw, signY0 - glassY0 + 0.6, 5.0, 12.0 + floor(rnd * 4.0), 1.0, 1.0, TEXA);
        float F = 0.04 + 0.96 * pow(1.0 - Vt.z, 5.0);
        Surf gl = (Surf)0; gl.alb = ((float3)(0.02)); gl.rough = 0.04; gl.metal = 0.0; gl.n = float3(0.0, 0.0, 1.0);
        gl.emis = room * uShopGain * (1.0 - F);
        Surf fr = (Surf)0; fr.alb = rnd > 0.4 ? float3(0.05, 0.05, 0.055) : float3(0.35, 0.28, 0.18); fr.rough = 0.35; fr.metal = 0.8; fr.n = float3(0, 0, 1); fr.emis = ((float3)(0.0));
        float fm = max(mull, door * 0.0);
        Surf rv = base; rv.alb *= 0.6; rv.n = float3(gp.x < 0.0 ? 1.0 : (gp.x > gw ? -1.0 : 0.0), gp.y < glassY0 ? 1.0 : (gp.y > signY0 ? -1.0 : 0.0), 0.3);
        rv.n = normalize(rv.n);
        s.alb = lerp(gl.alb, fr.alb, fm); s.rough = lerp(gl.rough, fr.rough, fm); s.metal = lerp(gl.metal, fr.metal, fm);
        s.n = float3(0, 0, 1); s.emis = gl.emis * (1.0 - fm);
        
        s.alb = lerp(rv.alb, s.alb, inG); s.rough = lerp(rv.rough, s.rough, inG); s.metal = lerp(0.0, s.metal, inG);
        s.n = normalize(lerp(rv.n, s.n, inG)); s.emis *= inG;
        gGlass = inG * (1.0 - fm); gF0 = 0.07;
      }
    }
    o.alb = lerp(o.alb, s.alb, inner); o.rough = lerp(o.rough, s.rough, inner); o.metal = lerp(o.metal, s.metal, inner);
    o.n = normalize(lerp(o.n, s.n, inner)); o.emis = s.emis * inner;
    gGlass *= inner;
    return o;
  }

  
  float fh = vF.x;
  float yy = y - gH;
  float fl = floor(yy / fh);
  float fy = yy - fl * fh;
  float margin = vW.w;
  float usable = faceW - 2.0 * margin;
  float nb = max(1.0, floor(usable / vF.y + 0.5));
  float bw = usable / nb;
  float ux = u - margin;
  float bi = floor(ux / bw);
  float fx = ux - bi * bw;
  float ww = bw * vF.z;
  float wh = fh * vF.w;
  float wx0 = (bw - ww) * 0.5;
  float wy0 = (fh - wh) * (curtain ? 0.72 : 0.42);
  
  
  
  
  
  
  bool zOK = !curtain && !ribbon && !deco && style < 1.5 && Lw < 3.5; 
  bool pOK = !curtain && !ribbon && !deco && style < 1.5; 
  float zH1 = frac(seed * 2.37 + 0.11), zH2 = frac(seed * 4.73 + 0.59), zH3 = frac(seed * 8.19 + 0.27), zH4 = frac(seed * 1.61 + 0.83);
  float zNf = floor((topY - gH) / fh + 0.01);
  float zBase = (zOK && zNf >= 5.0) ? 1.0 + step(0.55, zH1) * step(9.0, zNf) : 0.0;
  float zCap = (zOK && zNf >= 6.0) ? 1.0 + step(0.6, zH2) * step(11.0, zNf) : 0.0;
  float zCapY = (zNf - zCap) * fh;                       
  bool zInBase = zOK && fl < zBase;
  bool zInCap = zOK && zCap > 0.0 && yy >= zCapY;
  bool zPaired = zOK && bw > 2.15 && zH4 < 0.42 && !zInBase && !zInCap;
  float zBayK = 3.0 + floor(zH4 * 3.0);                    
  float zH5 = frac(seed * 3.31 + 0.47);                     
  float zMidK = (pOK && zNf - zBase - zCap >= 11.0) ? 6.0 + floor(zH5 * 3.0) : 0.0; 
  bool zMidF = zMidK > 0.5 && !zInCap && fl > zBase + 0.5 && gmod(fl - zBase, zMidK) < 0.5 && fl <= zNf - zCap - 3.0; 
  if (zPaired) { 
    float hb = bw * 0.5; float bi2 = floor(ux / hb); float par = gmod(bi2, 2.0);
    bw = hb; bi = bi2; fx = ux - bi2 * hb;
    ww = min(hb * 0.8, ww * 0.62); wx0 = par < 0.5 ? hb - ww - 0.09 : 0.09;
  }
  if (zInBase) { wh = min(fh - 0.5, wh * 1.14); wy0 = (fh - wh) * 0.5; }
  if (zInCap && zH2 > 0.3) { wh = min(fh - 0.45, wh * 1.08); wy0 = (fh - wh) * 0.4; }
  
  float valid = boxAA(ux, 0.0, usable, aw) * boxAA(yy, 0.0, topY - gH - (curtain ? 0.2 : 1.2), ah);
  float cellR = fh1(float2(bi + seed * 3.7, fl + seed * 1.3));
  float cellR2 = fh1(float2(fl * 1.7 + seed, bi * 2.3 - seed));
  float lod = clamp(max(aw / bw, ah / fh) * 3.0 - 0.6, 0.0, 1.0);
  
  
  float wv = 1.0 - smoothstep(0.5, 0.9, max(aw / bw, ah / fh));
  float cBl = step(0.72, cellR2) * min(1.0, (cellR2 - 0.72) * 4.0); 
  
  
  float zR = 0.5;
  if (curtain) {
    float zF = 8.0 + floor(frac(seed * 3.91 + 0.13) * 8.0);
    zR = fh1(float2(floor(fl / zF) + seed * 0.37, seed * 5.1 + 0.7));
    float bt = 0.58 + 0.3 * zR;
    cBl = step(bt, cellR2) * min(1.0, (cellR2 - bt) * 4.0);
  }
  float depth = vX.w;
  if (zOK) depth = max(depth, 0.16) * 1.3; 
  if (pOK && !zOK) o.alb *= 0.955 + 0.09 * fh1(float2(fl * 0.37 + seed, floor(bi / 3.0) + seed * 2.1)); 
  if (pOK) { 
    
    float2 mq = float2(u * 0.085 + seed * 0.71, vFac.y * 0.11);
    float m1 = tNoise.SampleGrad(tNoiseSampler, mq, gDx * 0.085, gDy * 0.11).r, m2 = tNoise.SampleGrad(tNoiseSampler, mq * 2.7 + 0.43, gDx * 0.23, gDy * 0.3).g;
    float mt = 0.62 * m1 + 0.38 * m2;
    o.alb *= (0.86 + 0.28 * smoothstep(0.2, 0.8, mt)) * lerp(((float3)(1.0)), float3(1.04, 0.99, 0.95), smoothstep(0.55, 0.8, m2));
  }
  if (zOK) { 
    if (zInBase) {
      float Lz = Lb < 5.5 && Lb > 2.5 ? Lb : 3.0;
      Surf bs = wallSurf(float2(u, vFac.y), Lz, float3(0.9, 0.88, 0.84) * (0.9 + 0.2 * nz2.r) * lerp(0.72, 1.0, smoothstep(0.0, 2.5, y)), TEXA);
      float rH = 0.56, ry = gmod(y, rH), row = floor(y / rH);
      float jy = 1.0 - boxAA(ry, 0.035, rH, ah);                                   
      float jx = 1.0 - boxAA(gmod(u + gmod(row, 2.0) * 0.6, 1.2), 0.02, 1.2, aw);     
      bs.alb *= (1.0 - 0.55 * jy) * (1.0 - 0.3 * jx) * (0.94 + 0.12 * fh1(float2(floor((u + gmod(row, 2.0) * 0.6) / 1.2), row + seed)));
      bs.n = normalize(float3(0.0, jy * (ry < 0.02 ? -0.8 : 0.8), 1.0));
      o = bs;
    } else if (zInCap) {
      if (zH2 > 0.5) { Surf cs = wallSurf(float2(u, vFac.y), 3.0, float3(0.86, 0.84, 0.79) * (0.9 + 0.2 * nz2.g), TEXA); cs.alb *= 1.0 - 0.18 * smoothstep(0.5, 0.85, nz.b); o = cs; }
      else o.alb *= float3(1.06, 1.04, 1.02);
    }
    
    if (zH1 > 0.4 && !zInBase && faceW > 6.0) {
      float qr = floor(y / 0.62), qw = gmod(qr, 2.0) < 0.5 ? 0.95 : 0.55;
      float qm = max(1.0 - boxAA(u, qw, faceW - qw, aw), 0.0) * step(0.0, yy);
      if (qm > 0.0) {
        Surf qs = wallSurf(float2(u, vFac.y), 3.0, float3(0.84, 0.82, 0.77) * (0.9 + 0.2 * nz2.b), TEXA);
        float qj = 1.0 - boxAA(gmod(y, 0.62), 0.03, 0.62, ah);
        qs.alb *= 1.0 - 0.45 * qj; qs.n = normalize(float3(0.0, 0.5 * qj, 1.0));
        o.alb = lerp(o.alb, qs.alb, qm); o.n = normalize(lerp(o.n, qs.n, qm)); o.rough = lerp(o.rough, qs.rough, qm);
      }
    }
    
    if (!zPaired && !zInBase && !zInCap && zH3 > 0.25) {
      bool pR = gmod(bi + 1.0, zBayK) < 0.5 && fx > wx0 + ww, pL = gmod(bi, zBayK) < 0.5 && bi > 0.5 && fx < wx0;
      if (pR || pL) {
        float e0 = pR ? fx - (wx0 + ww) : fx + (bw - wx0 - ww), pw2 = bw - ww;       
        float edgeL = 1.0 - boxAA(e0, 0.07, 99.0, aw), edgeR = 1.0 - boxAA(e0, -99.0, pw2 - 0.07, aw);
        if (zH3 > 0.62) { 
          Surf ps = wallSurf(float2(u, vFac.y), 3.0, float3(0.84, 0.82, 0.77) * (0.9 + 0.2 * nz2.b), TEXA);
          ps.alb *= 1.0 - 0.4 * (1.0 - boxAA(gmod(y, 0.62), 0.03, 0.62, ah));
          o.alb = ps.alb; o.rough = ps.rough;
        } else o.alb *= 0.8 + 0.07 * frac(seed * 3.3); 
        o.alb *= 1.0 + 0.3 * edgeL - 0.4 * edgeR;
        o.n = normalize(o.n + float3(0.8 * edgeL - 0.8 * edgeR, 0.0, 0.0));
      }
    }
  }

  
  float inWx = boxAA(fx, wx0, wx0 + ww, aw);
  float inWy = boxAA(fy, wy0, wy0 + wh, ah);
  
  float zArch = zInCap && zH2 > 0.3 && zH2 < 0.8 ? 1.0 : 0.0;
  float archO = 1.0;
  if (zArch > 0.5) { float ar = ww * 0.5, acy = wy0 + wh - ar; float2 dq = float2(fx - wx0 - ar, max(fy - acy, 0.0)); archO = 1.0 - smoothstep(ar - aw, ar + aw, length(dq)); }
  float open = inWx * inWy * valid * archO;
  
  float2 off = float2(-Vt.x, -Vt.y) / Vt.z * depth;
  float2 gp = float2(fx, fy) + off;
  float inG = boxAA(gp.x, wx0, wx0 + ww, aw) * boxAA(gp.y, wy0, wy0 + wh, ah);
  if (zArch > 0.5) { float ar = ww * 0.5, acy = wy0 + wh - ar; float2 dq = float2(gp.x - wx0 - ar, max(gp.y - acy, 0.0)); inG *= 1.0 - smoothstep(ar - aw, ar + aw, length(dq)); }
  float2 gq = float2((gp.x - wx0) / ww, (gp.y - wy0) / wh);

  
  bool resid = vX.x > 0.5;
  float tile = resid ? 6.0 + floor(cellR2 * 6.0) : floor(cellR2 * 6.0);
  float lit = step(0.55, frac(cellR * 7.13));
  float3 room = interior(float2(gp.x, gp.y), dirIn, bw, fh, curtain ? 6.0 : 4.0, tile, lit, 0.0, TEXA);
  float F = 0.04 + 0.96 * pow(1.0 - Vt.z, 5.0);
  Surf gl = (Surf)0;
  float gsel = vX.z;
  float3 gt = gsel < 0.5 ? float3(0.5, 0.61, 0.72) : (gsel < 1.5 ? float3(0.4, 0.57, 0.58) : (gsel < 2.5 ? float3(0.5, 0.56, 0.6) : (gsel < 3.5 ? float3(0.55, 0.5, 0.42) : float3(0.66, 0.74, 0.82))));
  
  
  bool lowIron = gsel > 3.5 && gsel < 4.5;
  if (gsel > 4.5) gt = gsel < 5.5 ? float3(0.36, 0.55, 0.46) : (gsel < 6.5 ? float3(0.6, 0.72, 0.86) : float3(0.78, 0.64, 0.42));
  
  float sv = frac(seed * 5.31 + 0.17);
  float3 spC = sv < 0.25 ? gt * 0.08 : (sv < 0.72 ? float3(0.27, 0.285, 0.3) * (0.8 + 0.4 * frac(seed * 2.71)) : float3(0.42, 0.405, 0.37) * (0.85 + 0.3 * frac(seed * 1.93)));
  float spGl = sv < 0.25 ? 1.0 : 0.2; 
  if (sv > 0.88) spC = float3(0.3, 0.24, 0.17) * (0.8 + 0.4 * frac(seed * 2.71)); 
  if (curtain) spC *= 0.88 + 0.24 * zR; 
  
  float cw = 0.04 + 0.09 * frac(seed * 7.77);
  float cq = frac(seed * 4.39 + 0.5);
  float3 capC = cq < 0.4 ? float3(0.42, 0.44, 0.46) : (cq < 0.62 ? float3(0.13, 0.11, 0.09) : (cq < 0.82 ? float3(0.05, 0.055, 0.06) : float3(0.68, 0.69, 0.68)));
  if (lowIron) capC = float3(0.56, 0.58, 0.61); 
  if (curtain) { float glum = dot(gt, float3(0.2126, 0.7152, 0.0722)); gSpecTint = pow(gt / glum, ((float3)(1.7))); gSpecTint *= lerp(0.86 + 0.28 * cellR2, 1.0, 1.0 - wv);  } 
  if (curtain) {
    float3 sm = tNoise.SampleGrad(tNoiseSampler, vWPos.xz * 0.05 + float2(u, y) * 0.11, gDx * 0.11, gDy * 0.11).rgb;
    gl.alb = gt * (0.035 + 0.02 * cellR); 
    if (lowIron) gl.alb = gt * (0.13 + 0.03 * cellR); 
    if (vX.y > 2.5) gl.alb = float3(0.05, 0.052, 0.055) * (0.75 + 0.5 * step(0.5, frac(gq.y * 6.0))); 
    gl.alb = lerp(gl.alb, float3(0.3, 0.3, 0.28), 0.75 * cBl * step(1.0 - cBl, gq.y)); 
    gl.metal = 0.0;
    
    
    
    gl.rough = 0.02 + 0.025 * cellR2 * (1.0 - lod);

    
    gl.n = normalize(float3(float2(cellR - 0.5, cellR2 - 0.5) * 0.016 * (1.0 - smoothstep(0.02, 0.12, max(aw / bw, ah / fh))), 1.0)); 
    gl.emis = room * uInteriorGain * 0.3 * (1.0 - F);
    
    
    float2 ws = float2(0.07, 0.16);
    float3 wob = tNoise.SampleGrad(tNoiseSampler, float2(u, y) * ws + frac(seed * 0.73) * 7.0, gDx * ws, gDy * ws).rgb;
    
    
    gWob = ((float2)(0.0));
    gSpecTint *= 0.94 + 0.12 * zR;
    gl.alb *= 0.75 + 0.5 * zR; gSpecTint *= 0.86 + 0.28 * zR; 
  } else {
    gl.alb = ((float3)(0.015)); gl.metal = 0.0; gl.rough = 0.05 + 0.05 * cellR;
    gl.n = normalize(float3(float2(cellR - 0.5, cellR2 - 0.5) * 0.02 * (1.0 - smoothstep(0.02, 0.12, max(aw / bw, ah / fh))), 1.0));
    
    
    gl.emis = room * uInteriorGain * 2.0 * (1.0 - F);
    if (deco) gl.emis *= 0.5; 
    
    
    float bThr = deco ? 0.86 : (pOK ? 0.7 : 0.55); 
    if (pOK) gl.emis *= (0.42 + 0.6 * lit * step(0.55, cellR2)) * (0.7 + 0.6 * cellR2); 
    { float hs = smoothstep(0.55, 1.0, gq.y); gl.emis *= 1.0 - 0.5 * hs; } 
    
    float blind = cellR > bThr ? (cellR - bThr) * (pOK ? 2.6 : 1.8) : 0.0;
    float bl = step(1.0 - blind, gq.y);
    float3 bc = resid ? lerp(float3(0.85, 0.8, 0.7), float3(0.6, 0.35, 0.3), step(0.8, cellR2)) : float3(0.82, 0.82, 0.8);
    float slats = 0.85 + 0.15 * step(0.5, frac(gp.y * 25.0));
    if (pOK) bc *= 0.5; 
    
    
    
    float cR4 = fh1(float2(bi * 5.3 + seed * 1.9, fl * 3.1 + seed * 0.37));
    if (pOK) {
      float bq = frac(cellR * 23.7);
      bc = (bq < 0.3 ? float3(0.8, 0.78, 0.72) : (bq < 0.55 ? float3(0.78, 0.7, 0.55) : (bq < 0.72 ? float3(0.55, 0.58, 0.54) : (bq < 0.86 ? float3(0.2, 0.2, 0.21) : float3(0.7, 0.66, 0.6))))) * 0.55;
      float cSide = cR4 < 0.2 ? (cR4 < 0.08 ? 2.0 : 1.0) : 0.0;           
      float cw2 = 0.18 + 0.2 * frac(cR4 * 41.0);
      float onL = gq.x < cw2 ? 1.0 : 0.0, onR = gq.x > 1.0 - cw2 ? 1.0 : 0.0;
      float cur = cSide > 1.5 ? max(onL, onR) : (cSide > 0.5 ? (frac(cR4 * 13.0) < 0.5 ? onL : onR) : 0.0);
      float3 cc = frac(cR4 * 7.7) < 0.35 ? float3(0.62, 0.52, 0.4) : (frac(cR4 * 7.7) < 0.6 ? float3(0.5, 0.22, 0.18) : (frac(cR4 * 7.7) < 0.8 ? float3(0.3, 0.36, 0.42) : float3(0.75, 0.72, 0.64)));
      float fold = 0.8 + 0.2 * sin(gp.x * 38.0);
      gl.alb = lerp(gl.alb, cc * 0.5 * fold, cur); gl.rough = lerp(gl.rough, 0.9, cur); gl.emis *= 1.0 - cur;
      gl.emis += cur * cc * 0.1 * lit * uInteriorGain;
      gSashV = 0.45 + 1.15 * frac(cR4 * 3.3 + cellR2);
    }
    gl.alb = lerp(gl.alb, bc * slats * 0.8, bl); gl.rough = lerp(gl.rough, 0.8, bl); gl.emis *= (1.0 - bl);
    gl.emis += bl * bc * 0.12 * lit * uInteriorGain;
    
    
    gl.emis += (1.0 - bl) * float3(0.035, 0.042, 0.052) * (0.55 + 0.45 * gq.y) * (0.8 + 0.4 * cellR2) * (pOK ? 0.8 : 1.0); 
  }
  
  float mullW = curtain ? 0.0 : 0.05;
  float frame = 0.0;
  if (!curtain) {
    float fwm = mullW;
    frame = 1.0 - boxAA(gp.x, wx0 + fwm, wx0 + ww - fwm, aw) * boxAA(gp.y, wy0 + fwm, wy0 + wh - fwm, ah);
    if (!ribbon) frame = max(frame, 1.0 - boxAA(abs(gq.y - 0.52) * wh, 0.03, 99.0, ah));
    if (ww > 1.5 || ribbon) {
      float nmx = max(2.0, floor(ww / 1.2 + 0.5));
      frame = max(frame, 1.0 - boxAA(abs(frac(gq.x * nmx + 0.5) - 0.5) * ww / nmx, 0.025, 99.0, aw));
    }
  }
  float3 frameC = vX.y > 1.5 ? float3(0.9, 0.9, 0.87) : (vX.y > 0.5 ? float3(0.1, 0.1, 0.1) : float3(0.28, 0.2, 0.14));
  if (zOK) { 
    float fq = frac(seed * 3.97 + 0.41);
    frameC = fq < 0.3 ? float3(0.66, 0.65, 0.61) : (fq < 0.5 ? float3(0.1, 0.15, 0.12) : (fq < 0.7 ? float3(0.07, 0.07, 0.075) : (fq < 0.85 ? float3(0.3, 0.21, 0.15) : float3(0.55, 0.52, 0.45))));
    if (frac(cellR * 17.3) < 0.18) frameC = float3(0.42, 0.43, 0.44);
  }
  Surf win = (Surf)0;
  win.alb = lerp(gl.alb, frameC, frame); win.rough = lerp(gl.rough, 0.45, frame); win.metal = lerp(gl.metal, 0.3, frame);
  win.n = normalize(lerp(gl.n, float3(0, 0, 1), frame)); win.emis = gl.emis * (1.0 - frame);
  
  Surf rv = o;
  float3 rn = ((float3)(0.0));
  if (gp.x < wx0) rn.x = 1.0; else if (gp.x > wx0 + ww) rn.x = -1.0;
  if (gp.y < wy0) rn.y = 1.0; else if (gp.y > wy0 + wh) rn.y = -1.0;
  rv.n = normalize(rn + float3(0.0, 0.0, 0.15));
  rv.alb *= curtain ? 0.9 : 0.72;
  if (curtain) { rv.alb = float3(0.62, 0.64, 0.66); rv.metal = 0.9; rv.rough = 0.3; }
  win.alb = lerp(rv.alb, win.alb, inG); win.rough = lerp(rv.rough, win.rough, inG); win.metal = lerp(rv.metal, win.metal, inG);
  win.n = normalize(lerp(rv.n, win.n, inG)); win.emis *= inG;

  
  Surf wall = o;
  if (curtain) {
    
    float capX = 1.0 - boxAA(fx, cw, bw - cw, aw);
    float capY = 1.0 - boxAA(fy, cw, fh - cw, ah);
    float cap = max(capX, capY);
    Surf sp = o; sp.alb = spC; sp.metal = spGl > 0.5 ? 0.3 : 0.5; sp.rough = spGl > 0.5 ? 0.12 : 0.38;
    sp.n = float3(0.0, 0.0, 1.0); 
    Surf al = (Surf)0; al.alb = capC * (0.9 + 0.2 * nz2.r); al.metal = 0.85; al.rough = 0.42; 
    
    float cxp = fx < bw * 0.5 ? fx / cw : (bw - fx) / cw, cyp = fy < fh * 0.5 ? fy / cw : (fh - fy) / cw;
    al.n = normalize(float3(capX > 0.5 ? (fx < bw * 0.5 ? -1.0 : 1.0) * (1.0 - clamp(cxp, 0.0, 1.0)) * 0.7 : 0.0, capY > 0.5 ? (fy < fh * 0.5 ? -1.0 : 1.0) * (1.0 - clamp(cyp, 0.0, 1.0)) * 0.35 : 0.0, 1.0));
    al.rough = capY > 0.5 && capX < 0.5 ? 0.5 : al.rough; 
    al.emis = ((float3)(0.0));
    wall.alb = lerp(sp.alb, al.alb, cap); wall.metal = lerp(sp.metal, al.metal, cap); wall.rough = lerp(sp.rough, al.rough, cap);
    wall.n = normalize(lerp(sp.n, al.n, cap));
    
    win.alb = lerp(win.alb, al.alb, cap); win.metal = lerp(win.metal, al.metal, cap); win.rough = lerp(win.rough, al.rough, cap);
    win.n = normalize(lerp(win.n, al.n, cap)); win.emis *= 1.0 - cap;
  } else if (deco) {
    
    
    
    float sp = inWx * (1.0 - inWy) * valid;
    float spRib = boxAA(abs(fy - (fy < wy0 ? wy0 * 0.5 : (wy0 + wh + fh) * 0.5)), 0.0, 0.07, ah);
    Surf sps = o; sps.alb = lerp(float3(0.075, 0.078, 0.082), float3(0.2, 0.2, 0.19), 0.35 * frac(seed * 3.3)) * (0.85 + 0.3 * nz2.r) * (1.0 + 0.9 * spRib);
    sps.metal = 0.22; sps.rough = 0.62; sps.n = normalize(float3(0.0, -0.18, 1.0)); 
    wall.alb = lerp(o.alb, sps.alb, sp); wall.n = normalize(lerp(o.n, sps.n, sp)); wall.metal = lerp(o.metal, sps.metal, sp); wall.rough = lerp(o.rough, sps.rough, sp);
    
    float pe = boxAA(fx, wx0 - 0.12, wx0, aw) - boxAA(fx, wx0 + ww, wx0 + ww + 0.12, aw);
    wall.alb *= 1.0 + 0.12 * pe * valid;
  } else {
    
    float3 stone = float3(0.78, 0.75, 0.68);
    float lint = vX.y;
    float ext = 0.1;
    float inX = boxAA(fx, wx0 - ext, wx0 + ww + ext, aw) * valid;
    float sill = inX * boxAA(fy, wy0 - 0.12, wy0, ah);
    float head = inX * boxAA(fy, wy0 + wh, wy0 + wh + (lint > 1.5 ? 0.35 : 0.22), ah);
    if (zArch > 0.5) { 
      float ar = ww * 0.5, acy = wy0 + wh - ar; float2 dq = float2(fx - wx0 - ar, fy - acy);
      float rr = length(dq);
      head = step(0.0, dq.y) * (smoothstep(ar - aw, ar + aw, rr) - smoothstep(ar + 0.26 - aw, ar + 0.26 + aw, rr));
      head = max(head, boxAA(abs(dq.x), -1.0, 0.13, aw) * boxAA(fy, wy0 + wh - 0.05, wy0 + wh + 0.36, ah));
      head *= valid;
      lint = max(lint, 1.0);
    }
    if (zMidF) { head = inX * boxAA(fy, wy0 + wh, wy0 + wh + 0.42, ah); sill = inX * boxAA(fy, wy0 - 0.2, wy0, ah); lint = max(lint, 2.0); } 
    if (zInBase) head = 0.0; 
    
    
    float gdy = wy0 - 0.12 - fy, gcr = cellR;
    if (gdy < 0.0) { gdy += fh; gcr = fh1(float2(bi + seed * 3.7, fl + 1.0 + seed * 1.3)); }
    float gLn = 0.8 + 2.2 * frac(gcr * 3.3), gWd = ww + 0.35;
    float streak = grimeDecal(float2((fx - wx0 + 0.175) / gWd, gdy / gLn), float2(1.0 / gWd, 1.0 / gLn), floor(frac(gcr * 5.1) * 24.0), TEXA) * valid * 0.42;
    if (pOK) streak *= 0.45 + 1.1 * frac(gcr * 5.1); 
    wall.alb *= 1.0 - streak;
    float belt = 0.0;
    if (fl < 0.5) belt = boxAA(fy, -0.01, 0.35, ah); 
    belt = max(belt, boxAA(yy - (topY - gH - 1.2), 0.0, 0.4, ah)) * boxAA(ux, -margin - 1.0, usable + margin + 1.0, aw);
    if (zOK) { 
      float zb = 0.0, zs = 0.0;
      if (zBase > 0.0) { zb = max(zb, boxAA(yy, zBase * fh - 0.02, zBase * fh + 0.46, ah)); zs = max(zs, boxAA(yy, zBase * fh - 0.2, zBase * fh - 0.02, ah)); }
      if (zCap > 0.0) { zb = max(zb, boxAA(yy, zCapY - 0.38, zCapY + 0.02, ah)); zs = max(zs, boxAA(yy, zCapY - 0.52, zCapY - 0.38, ah)); }
      float strN = zH3 < 0.3 ? 0.0 : 2.0 + floor(zH3 * 4.0);
      if (strN > 0.5 && !zInBase && !zInCap && gmod(fl, strN) < 0.5) zb = max(zb, boxAA(fy, wy0 - 0.15, wy0, ah));
      
      
      
      if (zMidK > 0.5 && !zInBase && !zInCap) {
        float bj = floor((yy / fh - zBase) / zMidK + 0.5), bF = zBase + bj * zMidK;
        if (bj >= 1.0 && bF <= zNf - zCap - 3.0) {
          zb = max(zb, boxAA(yy, bF * fh - 0.02, bF * fh + 0.5, ah));
          zs = max(zs, boxAA(yy, bF * fh - 0.34, bF * fh - 0.02, ah));
        }
      }
      wall.alb *= 1.0 - 0.45 * zs * (1.0 - zb);
      belt = max(belt, zb);
    } else if (zMidK > 0.5) { 
      float bj = floor(yy / fh / zMidK + 0.5), bF = bj * zMidK, zb = 0.0, zs = 0.0;
      if (bj >= 1.0 && bF <= zNf - 3.0) { zb = boxAA(yy, bF * fh - 0.02, bF * fh + 0.5, ah); zs = boxAA(yy, bF * fh - 0.34, bF * fh - 0.02, ah); }
      wall.alb *= 1.0 - 0.45 * zs * (1.0 - zb);
      belt = max(belt, zb);
    }
    float st = max(max(sill, head), belt);
    Surf ss = wallSurf(float2(u, vFac.y), 3.0, ((float3)(1.0)), TEXA);
    ss.alb *= stone * 1.25;
    ss.n = normalize(float3(0.0, sill > 0.5 ? 0.7 : (head > 0.5 ? -0.25 : 0.2), 1.0));
    if (lint > 0.5 || belt > 0.5) {
      wall.alb = lerp(wall.alb, ss.alb, st); wall.n = normalize(lerp(wall.n, ss.n, st)); wall.rough = lerp(wall.rough, 0.8, st);
    } else { 
      wall.alb *= 1.0 - 0.18 * head;
      wall.alb = lerp(wall.alb, ss.alb, sill);
    }
  }
  
  wall.alb *= 1.0 - 0.1 * (inWx * boxAA(fy, wy0 - 0.3, wy0 + wh + 0.3, ah)) * (1.0 - open);

  Surf r = (Surf)0;
  r.alb = lerp(wall.alb, win.alb, open); r.rough = lerp(wall.rough, win.rough, open); r.metal = lerp(wall.metal, win.metal, open);
  r.n = normalize(lerp(wall.n, win.n, open)); r.emis = win.emis * open;
  float capW = 0.0;
  if (curtain) capW = max(1.0 - boxAA(fx, cw, bw - cw, aw), 1.0 - boxAA(fy, cw, fh - cw, ah));
  gGlass = open * inG * (1.0 - frame) * (1.0 - capW);
  if (curtain) gGlass = max(gGlass, (1.0 - open) * (1.0 - capW) * spGl * 0.8); 
  gF0 = curtain ? (lowIron ? 0.46 : (gsel > 5.5 ? 0.62 : (gsel > 4.5 ? 0.2 : 0.25))) * (0.85 + 0.3 * frac(seed * 6.83 + 0.37)) : 0.12; 
  if (pOK && !zOK) { gF0 = 0.085; gSash = 1.0; } 
  if (curtain && vX.y > 2.5) { gF0 = 0.03; gSash = 1.0; gSashV = 0.5; } 
  if (zOK) {
    
    gF0 = 0.085; gSash = 1.0; 
    
    
    float acRate = (resid ? 0.2 : 0.09) * (zInBase ? 0.3 : 1.0) * step(0.15, frac(seed * 6.61));
    float cR3 = fh1(float2(bi * 3.1 + seed * 0.71, fl * 5.7 - seed * 0.3));
    if (cR3 < acRate && valid > 0.5 && lod < 0.99) {
      float acW = min(0.72, ww - 0.1), acH = 0.42, acD = 0.3, cx = wx0 + 0.5 * ww + (frac(cR3 * 37.0) - 0.5) * max(ww - acW - 0.1, 0.0);
      float2 sh = float2(Vt.x, Vt.y) / Vt.z * acD;
      float2 p0 = float2(fx, fy), p1 = p0 + sh, pm = p0 + 0.5 * sh;
      float m0 = boxAA(p0.x, cx - 0.5 * acW, cx + 0.5 * acW, aw) * boxAA(p0.y, wy0, wy0 + acH, ah);
      float mm = boxAA(pm.x, cx - 0.5 * acW, cx + 0.5 * acW, aw) * boxAA(pm.y, wy0, wy0 + acH, ah);
      float m1 = boxAA(p1.x, cx - 0.5 * acW, cx + 0.5 * acW, aw) * boxAA(p1.y, wy0, wy0 + acH, ah);
      float hit = max(max(m0, mm), m1);
      if (hit > 0.0) {
        float gy = (p1.y - wy0) / acH;
        float3 acC = lerp(float3(0.62, 0.61, 0.57), float3(0.5, 0.52, 0.52), step(0.5, frac(cR3 * 91.0))) * (0.85 + 0.2 * nz2.r);
        float gr = step(0.5, frac(gy * 7.0)) * step(0.35, gy) * step(gy, 0.92);   
        Surf ac = (Surf)0; ac.metal = 0.3; ac.rough = 0.55; ac.emis = ((float3)(0.0));
        if (m1 > 0.5) { ac.alb = acC * (1.0 - 0.3 * gr); ac.n = float3(0.0, 0.0, 1.0); }
        else if (p1.y > wy0 + acH) { ac.alb = acC * 1.1; ac.n = float3(0.0, 1.0, 0.15); }           
        else if (p1.y < wy0) { ac.alb = acC * 0.4; ac.n = float3(0.0, -1.0, 0.15); }                
        else { ac.alb = acC * 0.8; ac.n = float3(p1.x < cx ? -1.0 : 1.0, 0.0, 0.2); }               
        ac.n = normalize(ac.n);
        float k = hit * (1.0 - lod);
        r.alb = lerp(r.alb, ac.alb, k); r.rough = lerp(r.rough, ac.rough, k); r.metal = lerp(r.metal, ac.metal, k);
        r.n = normalize(lerp(r.n, ac.n, k)); r.emis *= 1.0 - k; gGlass *= 1.0 - k;
      }
      
      float shd = boxAA(fx, cx - 0.5 * acW, cx + 0.5 * acW + 0.1, aw) * boxAA(fy, wy0 - 0.45, wy0, ah) * (1.0 - hit);
      float drip = boxAA(fx, cx + 0.12, cx + 0.2, aw) * step(fy, wy0) * (1.0 - smoothstep(0.0, 2.2, wy0 - fy));
      r.alb *= (1.0 - 0.45 * shd * (1.0 - smoothstep(0.0, 0.45, wy0 - fy))) * (1.0 - 0.3 * drip);
    }
  }
  
  
  if (lod > 0.0) {
    float wf = 1.8; 
    float cxw = pbox(ux, bw, wx0, wx0 + ww, aw * wf);
    float cyw = pbox(yy, fh, wy0, wy0 + wh, ah * wf);
    float cov = cxw * cyw * valid;
    float3 roomAvg = tInterior.SampleLevel(tInteriorSampler, float2((gmod(tile, 4.0) + 0.5) / 4.0, 1.0 - (floor(tile / 4.0) + 0.5) / 4.0), 9.0).rgb;
    Surf a = (Surf)0;
    a.n = float3(0, 0, 1); a.metal = 0.0;
    if (curtain) {
      float capx = 1.0 - pbox(fx, bw, cw, bw - cw, aw * wf);
      float capy = 1.0 - pbox(yy, fh, cw, fh - cw, ah * wf);
      float cap = clamp(capx + capy - capx * capy, 0.0, 1.0);
      float3 glc = gt * ((lowIron ? 0.13 : 0.05) + 0.03 * cellR); 
      glc *= 0.75 + 0.5 * zR; 
      if (vX.y > 2.5) glc = float3(0.05, 0.052, 0.055); 
      glc = lerp(glc, float3(0.3, 0.3, 0.28), 0.75 * cBl * cBl * lerp(0.5, 1.0, wv)); 
      float3 capc = capC * (0.9 + 0.2 * nz2.r);
      float vis = cyw * valid;
      a.alb = lerp(lerp(spC, glc, vis), capc, cap);
      a.rough = lerp(lerp(spGl > 0.5 ? 0.1 : 0.38, 0.06, vis), 0.42, cap);
      a.metal = cap * 0.85 + (1.0 - cap) * (1.0 - vis) * (spGl > 0.5 ? 0.3 : 0.5);
      gGlass = lerp(gGlass, (1.0 - cap) * lerp(spGl * 0.8, 1.0, vis), lod);
      a.emis = roomAvg * uInteriorGain * 0.25 * vis * (1.0 - cap) * (0.6 + 0.8 * lit);
    } else {
      float3 avgGlass = float3(0.035, 0.038, 0.042);
      { 
        
        float thr = deco ? 0.86 : (pOK ? 0.8 : 0.55), bf = cellR > thr ? min(1.0, (cellR - thr) * 1.8) : 0.0; 
        float3 bcF = resid ? lerp(float3(0.85, 0.8, 0.7), float3(0.6, 0.35, 0.3), step(0.8, cellR2)) : float3(0.82, 0.82, 0.8);
        float3 wvC = avgGlass * (0.55 + 0.9 * cellR2) + roomAvg * 0.08 * lit;
        wvC = lerp(wvC, bcF * 0.55, bf);
        float meanB = deco ? 0.02 : (pOK ? 0.06 : 0.2); 
        avgGlass = lerp(lerp(avgGlass, bcF * 0.55, meanB), wvC, wv);
      }
      float3 wallC = o.alb;
      if (deco) { 
        float3 spd = lerp(float3(0.075, 0.078, 0.082), float3(0.2, 0.2, 0.19), 0.35 * frac(seed * 3.3)) * (0.85 + 0.3 * nz2.r);
        wallC = lerp(o.alb, lerp(spd, avgGlass, cyw), cxw * valid);
        a.alb = wallC;
        a.metal = 0.2 * cxw * valid * (1.0 - cyw);
      } else {
        a.alb = lerp(wallC, avgGlass, cov);
      }
      a.alb *= 1.0 - 0.1 * cxw * valid * (1.0 - cyw); 
      a.rough = lerp(o.rough, 0.12, cov);
      gGlass = lerp(gGlass, cov, lod);
      a.emis = (roomAvg * 0.25 * (0.4 + 1.2 * lit) + float3(0.03, 0.036, 0.045)) * uInteriorGain * cov * (pOK ? 0.7 : (deco ? 0.5 : 1.0)); 
    }
    r.alb = lerp(r.alb, a.alb, lod); r.rough = lerp(r.rough, a.rough, lod); r.metal = lerp(r.metal, a.metal, lod);
    r.n = normalize(lerp(r.n, a.n, lod)); r.emis = lerp(r.emis, a.emis, lod);
  }
  
  if (uNightK > 0.0 && vWPos.y > 7.0) {
    float nr = frac(cellR * 13.7 + cellR2 * 5.3);
    float nsw = frac(sin(floor(uDnTime / (45.0 + 60.0 * cellR2) + cellR * 17.0) * 91.7 + cellR * 311.0) * 4375.5); 
    
    
    
    
    float flR = fh1(float2(fl * 3.1 + seed * 7.7, seed * 2.9 + 0.37));
    float hB = frac(seed * 13.37);
    bool officeT = curtain || ribbon;
    float sec = step(0.18, fh1(float2(floor(cellR * 5.0) + seed * 2.3, fl + 0.5)));   
    float nThr = officeT ? (flR > 0.55 + 0.2 * hB ? 0.12 + 0.88 * (1.0 - sec) : 0.965) : (flR > 0.93 ? 0.25 : 0.6);
    float3 nt = (float3)0;
    if (officeT) nt = hB < 0.68 ? float3(0.8, 0.93, 1.15) : float3(1.08, 0.94, 0.76);
    else {
      float wt = frac(nr * 9.1);
      nt = wt < 0.55 ? float3(1.18, 0.82, 0.5) : (wt < 0.85 ? float3(1.1, 0.9, 0.66) : float3(1.2, 0.72, 0.4));
      float tv = step(0.88, frac(nr * 5.3 + cellR2));
      nt = lerp(nt, float3(0.5, 0.68, 1.15) * (0.7 + 0.3 * sin(uDnTime * 7.0 + nr * 40.0) * sin(uDnTime * 3.1 + nr * 13.0)), tv);
    }
    r.emis *= lerp(((float3)(1.0)), (nr > nThr) != (nsw < 0.1) ? nt * (0.75 + 0.85 * frac(nr * 7.3)) : ((float3)(0.035)), uNightK);
  }
  if (uNightK > 0.0 && abs(vWN.y) > 0.6) r.emis *= 1.0 - uNightK; 
  
  
  
  
  if (!deco && topY - gH > 36.0) {
    float hM = frac(seed * 2.93 + 0.41), hK = frac(seed * 6.17 + 0.23);
    float M = 9.0 + floor(hM * 5.0) * 4.0; 
    float mech = pbox(yy + 0.5 * fh, M * fh, (M - 1.0) * fh, M * fh, ah * 1.3) * step(0.5, hK) * step(3.0 * fh, topY - gH - yy) * (curtain && lowIron ? 0.0 : 1.0); 
    float crownH = (curtain ? 1.0 : 1.4) * fh + (hM > 0.55 ? fh : 0.0);
    float crownB = boxAA(yy, topY - gH - crownH, topY - gH + 2.0, ah) * step(0.2, frac(seed * 3.17)) * ((curtain || ribbon || topY - gH > 70.0) ? 1.0 : 0.0)  * (curtain && lowIron ? 0.0 : 1.0); 
    float band = max(mech, crownB) * boxAA(ux, -0.05, usable + 0.05, aw) * step(0.0, yy);
    if (zOK) band = 0.0; 
    float pierM = 0.0, finN = 0.0;
    bool roundT = gHs < -0.015 && gHs > -0.03; 
    if ((curtain && hK > 0.45) || roundT) { 
      float K = roundT ? 1.0 + floor(frac(seed * 9.31) * 2.0) : 2.0 + floor(frac(seed * 9.31) * 4.0), pw = (roundT ? 0.34 : 0.3) + 0.2 * frac(seed * 1.77);
      pierM = pbox(ux + 0.5 * pw, K * bw, 0.0, pw, aw * 1.3) * valid;
      float ft = gmod(ux + 0.5 * pw, K * bw) / pw; 
      finN = step(ft, 1.0) * (ft * 2.0 - 1.0) * 0.85 * (1.0 - lod);
    }
    if (band > 0.001 || pierM > 0.001) {
      float sl = pbox(yy, 0.32, 0.0, 0.13, ah * 1.2); 
      float3 louv = (curtain ? lerp(capC, float3(0.2, 0.21, 0.22), 0.78) : lerp(o.alb * 0.55, float3(0.2, 0.21, 0.22), 0.6)) * (1.0 - 0.45 * sl) * (0.9 + 0.2 * nz2.g);
      
      float stile = 1.0 - pbox(fx, bw, cw + 0.03, bw - cw - 0.03, aw * 1.3);
      louv = lerp(louv, curtain ? capC : o.alb * 1.05, stile * 0.8);
      r.alb = lerp(r.alb, louv, band); r.rough = lerp(r.rough, 0.55, band); r.metal = lerp(r.metal, curtain ? 0.6 : 0.2, band);
      r.n = normalize(lerp(r.n, float3(0.0, -0.3 * (1.0 - lod), 1.0), band)); 
      float3 pc = lerp(capC, float3(0.62, 0.63, 0.63), step(0.62, frac(seed * 4.39 + 0.5)) * 0.4) * (0.85 + 0.3 * nz2.r);
      if (roundT && !curtain) pc = o.alb * float3(1.1, 1.09, 1.07); 
      float pm = pierM * (1.0 - band);
      r.n = normalize(lerp(r.n, float3(finN, 0.0, 1.0), pm * (1.0 - lod)));
      r.alb = lerp(r.alb, pc, pm); r.rough = lerp(r.rough, 0.38, pm); r.metal = lerp(r.metal, 0.8, pm); r.emis *= 1.0 - pm; gGlass *= 1.0 - pm;
    }
  }
  if (curtain) r.n = normalize(r.n + float3(gWob, 0.0) * clamp(gGlass, 0.0, 1.0));
  
  
  if (tierY > 1.0) {
    float dyT = vFac.y - tierY;
    float aoT = 0.36 * (1.0 - smoothstep(0.0, 4.5, dyT)) + 0.14 * (1.0 - smoothstep(0.0, 20.0, dyT));
    r.alb *= 1.0 - aoT; r.emis *= 1.0 - 0.6 * aoT; gGlass *= 1.0 - 0.5 * aoT;
  }
  return r;
}
float4 glassMirror(float3 wp, float3 wn, TEXP) {
  if (uGMOn < 0.5) return ((float4)(0.0));
  float pd = dot(wp, uGMPlane.xyz) - uGMPlane.w;
  float pm = smoothstep(0.96, 0.99, dot(wn, uGMPlane.xyz)) * (1.0 - smoothstep(0.2, 0.45, abs(pd)));
  if (pm <= 0.0) return ((float4)(0.0));
  float4 rp = mul(float4(wp, 1.0), uGMMat);
  if (rp.w <= 0.0) return ((float4)(0.0));
  float2 ruv = rp.xy / rp.w;
  float2 e = smoothstep(0.0, 0.03, ruv) * smoothstep(1.0, 0.97, ruv);
  float4 m = tGM.Sample(tGMSampler, ruv);
  return float4(m.rgb, clamp(m.a, 0.0, 1.0) * pm * e.x * e.y);
}
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	

vFac = uv; vF = aF; vS = aS; vW = aW; vX = aX; vTint = aTint;
float4 fwp = float4(transformed, 1.0);
vWPos = fwp.xyz; vWN = normalize(objectNormal);



}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	Surf FS = facade(TEXA); diffuseColor.rgb = FS.alb;

	

	

	

	

	roughnessFactor = FS.rough;

	metalnessFactor = FS.metal;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	
        {
          float3 Nw = normalize(vWN);
          float3 Tw = Nw.y > 0.5 ? float3(1.0, 0.0, 0.0) : (Nw.y < -0.5 ? float3(1.0, 0.0, 0.0) : normalize(cross(float3(0.0, 1.0, 0.0), Nw)));
          float3 Bw = Nw.y > 0.5 ? float3(0.0, 0.0, -1.0) : (Nw.y < -0.5 ? float3(0.0, 0.0, 1.0) : float3(0.0, 1.0, 0.0));
          float3 nw = normalize(Tw * FS.n.x + Bw * FS.n.y + Nw * FS.n.z);
          normal = normalize((float4(nw, 0.0)).xyz);
        }

	

	

	
totalEmissiveRadiance += FS.emis;

	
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
G.aF = float4(U1.x, U1.y, U2.x, U2.y);
G.aS = float4(U3.x, U3.y, U4.x, U4.y);
G.aTint = float3(U5.x, U5.y, U6.x);
G.vmain(TEXA);
float3 c = G.fmain(TEXA);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);

}
struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, i.uv, i.uv, tWallC, tWallCSampler, tWallN, tWallNSampler, tWallH, tWallHSampler, tDetail, tDetailSampler, tInterior, tInteriorSampler, tSigns, tSignsSampler, tNoise, tNoiseSampler, tGM, tGMSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, i.uv, i.uv, i.uv, i.uv, i.uv, tWallC, tWallCSampler, tWallN, tWallNSampler, tWallH, tWallHSampler, tDetail, tDetailSampler, tInterior, tInteriorSampler, tSigns, tSignsSampler, tNoise, tNoiseSampler, tGM, tGMSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
