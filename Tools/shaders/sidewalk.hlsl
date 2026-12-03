#define TEXP Texture2D tCol, SamplerState tColSampler, Texture2D tNrm, SamplerState tNrmSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tCurb, SamplerState tCurbSampler
#define TEXA tCol, tColSampler, tNrm, tNrmSampler, tNoise, tNoiseSampler, tCurb, tCurbSampler
struct SB_sidewalk {
  float4 vRect;
  float3 vWP;
  float3 vWN;
  float3 sN;
  float sR;
  float3 cameraPosition;

float gmod(float x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float2 y) { return x - y * floor(x / y); }
float3 gmod(float3 x, float y) { return x - y * floor(x / y); }

void initG() {  }
float curbJ(float a, float fw) { float x = abs(frac(a / 2.4) - 0.5) * 2.4, w = max(0.012, fw * 1.5); return 0.45 * smoothstep(1.2 - w, 1.2, x) * (0.012 / w); }
float3 walk(TEXP) {
        float2 p = vWP.xz;
        float2 fwP = fwidth(p); 
        float3 nz = tNoise.Sample(tNoiseSampler, p / 53.0).rgb;
        float d = min(min(p.x - vRect.x, vRect.z - p.x), min(p.y - vRect.y, vRect.w - p.y));
        if (vWN.y < 0.5) {
          
          float2 q = float2(p.x + p.y, vWP.y) / 1.3;
          float3 c = tCurb.Sample(tCurbSampler, q).rgb * 0.92; 
          c *= 1.0 - curbJ(p.x + p.y, fwP.x + fwP.y); 
          c *= lerp(0.55, 1.0, smoothstep(-0.02, 0.14, vWP.y));
          sR = 0.85; sN = float3(0.0, 0.0, 1.0);
          return c;
        }
        float2 uv = p / 6.0; 
        float3 c = tCol.Sample(tColSampler, uv).rgb;
        float3 n = tNrm.Sample(tNrmSampler, uv).rgb;
        float curb = 1.0 - smoothstep(0.26, 0.3, d);
        if (curb > 0.0) {
          float3 cc = tCurb.Sample(tCurbSampler, p / 1.1 + 0.3).rgb * 0.97; 
          float cAl = (min(p.x - vRect.x, vRect.z - p.x) < min(p.y - vRect.y, vRect.w - p.y)) ? p.y : p.x;
          cc *= 1.0 - curbJ(cAl, max(fwP.x, fwP.y));
          c = lerp(c, cc, curb);
          n = lerp(n, float3(0.5, 0.5, 0.7), curb);
        }
        c *= 0.93 + 0.14 * nz.r; 
        c *= 1.0 - 0.12 * (1.0 - smoothstep(0.0, 1.2, abs(d - 0.3))) * nz.b;
        
        
        
        
        {
          float adist = length(vWP - cameraPosition);
          c *= lerp(1.0, 0.78, smoothstep(150.0, 900.0, adist));
          if (vRect.x < -5e4) {
            float2 hp = p / float2(0.9, 0.78);
            float row = floor(hp.y), cu = frac(hp.x + 0.5 * gmod(row, 2.0)), cv = frac(hp.y);
            float jn = 1.0 - smoothstep(0.0, 0.07, min(min(cu, 1.0 - cu), min(cv, 1.0 - cv)));
            float fwp = clamp(fwidth(hp.x) * 2.0, 0.0, 1.0);
            c *= float3(0.86, 0.82, 0.77) * (1.0 - 0.18 * jn * (1.0 - fwp));
            c *= lerp(1.0, 0.9, smoothstep(120.0, 600.0, adist));
          }
        }
        sR = lerp(n.b, 1.0, smoothstep(300.0, 1100.0, length(vWP - cameraPosition))); 
        float2 nxy = n.rg * 2.0 - 1.0; sN = normalize(float3(nxy, sqrt(max(0.0, 1.0 - dot(nxy, nxy)))));
        return c;

}
};