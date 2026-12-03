Texture2D tNoise; SamplerState tNoiseSampler;
Texture2D tDetail; SamplerState tDetailSampler;
float3 CustomExpr(float2 UV0, float4 VC, float3 WP, float3 CP, float3 N, float Time, float2 U1, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tDetail, SamplerState tDetailSampler, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {
#define TEXP Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tDetail, SamplerState tDetailSampler
#define TEXA tNoise, tNoiseSampler, tDetail, tDetailSampler
#define PI 3.141592653589793
#define PI2 6.283185307179586
#define HALF_PI 1.5707963267948966
#define RECIPROCAL_PI 0.3183098861837907
#define EPSILON 1e-6
#define STANDARD 
#define USE_COLOR
struct SB_city {
  float vDistFade;
  float aPart;
  float vPart;
  float3 vWP;
  float3 vWN;
  float2 vUv2;
  float4 uLodFrame;
  float dR;
  float dM;
  float3 dN;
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

void initG() { vDistFade = (float)0; aPart = (float)0; vPart = (float)0; vWP = (float3)0; vWN = (float3)0; vUv2 = (float2)0; uLodFrame = (float4)0; dR = (float)0; dM = (float)0; dN = (float3)0; WPOS = (float3)0; WN = (float3)0; UV0 = (float2)0; VC = (float4)0; cameraPosition = (float3)0; vUv = (float2)0; vMapUv = (float2)0; vEmissiveMapUv = (float2)0; vRoughnessMapUv = (float2)0; vMetalnessMapUv = (float2)0; vAlphaMapUv = (float2)0; vColor = (float4)0; vNormal = (float3)0; vViewPosition = (float3)0; fragCoord = (float4)0; diffuse = (float3)0; opacity = (float)0; roughness = (float)0; metalness = (float)0; emissive = (float3)0; diffuseColor = (float4)0; roughnessFactor = (float)0; metalnessFactor = (float)0; normal = (float3)0; totalEmissiveRadiance = (float3)0; _discard = (float)0; uLodFrame = float4(0.0, 0.1, 1.0, 0.0); diffuse = float3(1.0, 1.0, 1.0); opacity = 1.0; roughness = 0.75; metalness = 0.1; emissive = float3(0.0, 0.0, 0.0); fragCoord = float4(0, 0, 0.5, 1); }
float dfIGN(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }
void vmain(TEXP) {
 float3 position = WPOS; float3 normal = WN; float2 uv = UV0; float4 color = VC;
	

	

	

	

	

	float3 objectNormal = ((float3)(normal));

	

	

	

	float3 transformedNormal = objectNormal;

	

	float3 transformed = ((float3)(position));

	

	

	

	float4 mvPosition = float4( transformed, 1.0 );
        { float3 wp = (float4(transformed, 1.0)).xyz; vDistFade = clamp((450.0 - length(wp.xz - cameraPosition.xz)) / 130.0, 0.0, 1.0); }

	

	

	float4 worldPosition = float4( transformed, 1.0 );

	

	
vPart = aPart; vWP = (float4(transformed, 1.0)).xyz; vWN = normalize(objectNormal); vUv2 = uv;


}
float3 fmain(TEXP) {
diffuseColor = ((float4)(1.0)); roughnessFactor = 1.0; metalnessFactor = 0.0; normal = vNormal; totalEmissiveRadiance = ((float3)(0.0));
	
        if (vDistFade < 0.999 && frac(dfIGN(fragCoord.xy + 7.0) + uLodFrame.x * 1.618034) >= vDistFade) { _discard = 1.0; return float3(0, 0, 0); }

	diffuseColor = float4( diffuse, opacity );

	
	totalEmissiveRadiance = emissive;

	

	

	diffuseColor *= vColor;
      {
        int P = (int)(vPart + 0.5);
        float3 N = normalize(vWN);
        float2 tp = abs(N.y) > 0.6 ? vWP.xz : (abs(N.x) > abs(N.z) ? vWP.zy : vWP.xy);
        float3 nz = tNoise.Sample(tNoiseSampler, tp / 7.0).rgb, nz2 = tNoise.Sample(tNoiseSampler, tp / 1.3).rgb;
        dR = 0.7; dM = 0.0; dN = float3(0.0, 0.0, 1.0);
        float grime = smoothstep(0.35, 0.8, nz.r) * 0.35 + (1.0 - smoothstep(0.0, 0.6, frac(vWP.y) + nz2.g * 0.2)) * 0.0;
        if (P == 0) { dR = 0.45 + 0.3 * nz2.g; dM = 0.2; diffuseColor.rgb *= 1.0 - grime * 0.5;
          
          if (abs(N.y) < 0.5) diffuseColor.rgb *= 1.0 - 0.25 * smoothstep(0.55, 0.9, tNoise.Sample(tNoiseSampler, float2(tp.x * 0.9, tp.y * 0.05)).g); }
        else if (P == 1) { 
          float st = frac(vUv2.x * 48.0);
          float seam = smoothstep(0.0, 0.06, st) * smoothstep(1.0, 0.94, st);
          float board = frac(sin(floor(vUv2.x * 48.0) * 91.7) * 4375.5);
          diffuseColor.rgb *= (0.75 + 0.35 * board) * lerp(0.55, 1.0, seam) * (0.8 + 0.4 * nz2.b);
          diffuseColor.rgb *= lerp(((float3)(1.0)), float3(0.88, 0.9, 0.88), smoothstep(0.4, 0.9, nz.g));
          dR = 0.85; dN = normalize(float3((1.0 - seam) * sign(st - 0.5) * 0.6, 0.0, 1.0)); }
        else if (P == 2) { dR = 0.5 + 0.3 * nz2.r; dM = 0.7; diffuseColor.rgb *= lerp(((float3)(1.0)), float3(1.25, 0.92, 0.75), smoothstep(0.55, 0.85, nz2.g) * 0.5); }
        else if (P == 3) { dR = 0.06 + 0.25 * smoothstep(0.5, 0.9, nz2.g); dM = 0.0; diffuseColor.rgb = lerp(float3(0.02, 0.025, 0.03), ((float3)(0.2)), smoothstep(0.6, 0.95, nz2.g) * 0.5); }
        else if (P == 4) { dR = 0.9; diffuseColor.rgb *= 0.9 + 0.2 * nz2.b; }
        else if (P == 5) { dR = 0.85; diffuseColor.rgb *= 0.9 + 0.15 * nz2.r; }
        else if (P == 6) { dR = 0.35 + 0.25 * nz2.g; dM = 0.85; }
        else if (P == 7) { dR = 0.8; diffuseColor.rgb *= 0.9 + 0.2 * nz2.b; diffuseColor.rgb *= 1.0 - 0.3 * smoothstep(0.5, 0.9, nz.g); }
        else if (P == 8) { dR = 0.85; }
        else if (P == 10) { 
          dR = 0.5 + 0.3 * nz2.r; dM = 0.7;
          float fd = smoothstep(90.0, 170.0, length(cameraPosition - vWP));
          if (fd > 0.0 && frac(52.9829189 * frac(dot(fragCoord.xy, float2(0.06711056, 0.00583715)))) < fd) { _discard = 1.0; return float3(0, 0, 0); }
        }
        else if (P == 9) { 
          dM = 0.6; dR = 0.55 + 0.25 * nz2.r; diffuseColor.rgb *= lerp(((float3)(1.0)), float3(1.2, 0.92, 0.75), smoothstep(0.55, 0.85, nz2.g) * 0.4);
          if (abs(N.y) > 0.6) {
            float2 q = vWP.xz; float2 fw = fwidth(q);
            float2 pitch = float2(0.03, 0.10);
            
            float bx = abs(frac(q.x / pitch.x) - 0.5) * pitch.x, bz = abs(frac(q.y / pitch.y) - 0.5) * pitch.y;
            float onBar = max(step(pitch.x * 0.5 - 0.004, bx), step(pitch.y * 0.5 - 0.004, bz));
            float fine = max(fw.x / pitch.x, fw.y / pitch.y);
            if (fine < 0.25) { if (onBar < 0.5) { _discard = 1.0; return float3(0, 0, 0); } }
            else { 
              
              float dth = frac(52.9829189 * frac(dot(fragCoord.xy, float2(0.06711056, 0.00583715))));
              if (dth < 0.62 * (1.0 - smoothstep(1.5, 4.0, fine) * 0.4)) { _discard = 1.0; return float3(0, 0, 0); }
            }
          }
        }
        diffuseColor.rgb = lerp(((float3)(dot(diffuseColor.rgb, float3(0.2126, 0.7152, 0.0722)))), diffuseColor.rgb, 0.85); 
      }

	

	

	

	roughnessFactor = dR;

	metalnessFactor = dM;

	normal = normalize( vNormal ); float3 nonPerturbedNormal = normal; float3 geometryNormal = normal; float faceDirection = 1.0;

	
      { float3 Nw = normalize(vWN); float3 Tw = abs(Nw.y) > 0.9 ? float3(1.0, 0.0, 0.0) : normalize(cross(float3(0.0, 1.0, 0.0), Nw)); float3 Bw = cross(Nw, Tw);
        float3 nw = normalize(Tw * dN.x + Bw * dN.y + Nw * dN.z); if (dN.z < 0.999) normal = normalize((float4(nw, 0.0)).xyz); }

	

	

	

	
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
float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tNoise, tNoiseSampler, tDetail, tDetailSampler, r, m, e, a, wn); return float4(c + e + wn, r + m + a); }
RWByteAddressBuffer OutBuf;
[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); float r, m, a; float3 e, wn; float3 c = CustomExpr(i.uv, i.c, i.p.xyz, float3(0, 0, 0), float3(0, 0, 1), 0.0, i.uv, tNoise, tNoiseSampler, tDetail, tDetailSampler, r, m, e, a, wn); if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }
