#define TEXP Texture2D tCol, SamplerState tColSampler, Texture2D tNrm, SamplerState tNrmSampler, Texture2D tMacro, SamplerState tMacroSampler, Texture2D tNoise, SamplerState tNoiseSampler, Texture2D tDec, SamplerState tDecSampler
#define TEXA tCol, tColSampler, tNrm, tNrmSampler, tMacro, tMacroSampler, tNoise, tNoiseSampler, tDec, tDecSampler
struct SB_asphalt {
  float3 vWP;
  float3 vRoad;
  float3 aN;
  float aR;
  float gDecR;
  float3 cameraPosition;

float gmod(float x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float2 y) { return x - y * floor(x / y); }
float3 gmod(float3 x, float y) { return x - y * floor(x / y); }

void initG() { gDecR = 0.0; }
float3 asphalt(TEXP) {
        float2 p = vWP.xz;
        float3 c = tCol.Sample(tColSampler, p / 6.0).rgb * 0.88; 
        float3 c2 = tCol.Sample(tColSampler, float2(p.y, -p.x) / 7.3 + 0.37).rgb * 0.88;
        c = lerp(c, c2, 0.35);
        float3 nd = tNrm.Sample(tNrmSampler, p / 6.0).rgb;
        float3 m = tMacro.Sample(tMacroSampler, p / 64.0).rgb;
        float3 m2 = tMacro.Sample(tMacroSampler, float2(-p.y, p.x) / 151.0 + 0.5).rgb;
        float3 nz = tNoise.Sample(tNoiseSampler, p / 97.0).rgb;
        float bright = (0.8 + 0.4 * m.r) * (0.88 + 0.24 * m2.r) * (0.94 + 0.12 * nz.r); 
        c *= bright;
        
        
        
        int rk = (int)(vRoad.x + 0.5);
        float ax = p.x - vRoad.y, sz = p.y - vRoad.z;
        bool onAv = rk != 1, onSt = rk != 0;
        float track = 0.0, oil = 0.0, gutter = 0.0;
        if (onAv && !onSt) {
          float l = gmod(ax + 10.8, 3.6) - 1.8;
          track = exp(-pow((abs(l) - 0.85) / 0.3, 2.0));
          oil = exp(-pow(l / 0.45, 2.0));
          gutter = 1.0 - smoothstep(0.0, 0.8, 11.0 - abs(ax));
        } else if (onSt && !onAv) {
          float l = sz;
          track = exp(-pow((abs(l) - 0.9) / 0.35, 2.0)) * 0.8;
          oil = exp(-pow(l / 0.5, 2.0));
          float sh = 5.0 + (vRoad.x - 1.0) * 100.0; 
          if (sh > 6.0) { float l2 = gmod(abs(sz), 3.3) - 1.65; track = exp(-pow((abs(l2) - 0.85) / 0.3, 2.0)) * 0.8; oil = exp(-pow(l2 / 0.45, 2.0)); } 
          gutter = 1.0 - smoothstep(0.0, 0.7, sh - abs(sz));
        } else if (onSt && onAv) {
          track = 0.25; oil = 0.3;
        }
        float tv = 0.6 + 0.4 * nz.g;
        c *= 1.0 - 0.2 * track * tv; 
        float stain = m.b * oil;
        c *= 1.0 - 0.2 * stain - 0.05 * oil * nz.b; 
        c *= 1.0 - 0.36 * gutter * (0.6 + 0.4 * nz.b); 
        c = lerp(c, c * float3(0.95, 0.93, 0.9), gutter);
        
        float patchN = smoothstep(0.62, 0.78, tNoise.Sample(tNoiseSampler, p / 41.0 + 0.23).b) * 0.6;
        c *= 1.0 - 0.14 * patchN;
        
        
        {
          float s1 = tNoise.Sample(tNoiseSampler, p / 3.7 + 0.61).g, s2 = tNoise.Sample(tNoiseSampler, p / 1.3 + 0.17).r;
          float blot = smoothstep(0.66, 0.8, s1 * 0.75 + s2 * 0.35);
          float curbLane = rk == 0 ? smoothstep(6.5, 8.5, abs(ax)) : (rk == 1 ? smoothstep(2.0, 3.2, abs(sz)) : 0.3);
          c *= 1.0 - blot * (0.1 + 0.2 * curbLane);
        }
        
        
        {
          float li, lane0, along, cw;
          if (rk == 0) { li = floor((ax + 10.8) / 3.6); along = p.y; cw = 3.6; lane0 = ax + 10.8 - li * 3.6; }
          else if (rk == 1) { li = sz < 0.0 ? 30.0 : 31.0; along = p.x; cw = 5.0; lane0 = abs(sz) ; }
          else { li = 40.0 + floor(p.x / 9.0); along = p.y; cw = 9.0; lane0 = gmod(p.x, 9.0); }
          float seg = floor(along / 23.0 + li * 0.37);
          float hh = frac(sin(dot(float3(li, seg, vRoad.y * 0.013 + vRoad.z * 0.007), float3(12.9898, 78.233, 37.719))) * 43758.5453);
          float fu = frac(along / 23.0 + li * 0.37);
          float edge = smoothstep(0.0, 0.004, fu) * smoothstep(1.0, 0.996, fu) * smoothstep(0.0, 0.04, lane0) * smoothstep(cw, cw - 0.04, lane0);
          float rp = hh < 0.16 ? 1.13 : hh < 0.3 ? 0.84 : hh < 0.36 ? 1.22 : 1.0;
          c *= lerp(1.0, rp, edge * (0.75 + 0.25 * nz.r));
        }
        
        
        
        {
          float2 cg = float2(11.0, 13.0), cid2 = floor(p / cg), cf = p - cid2 * cg;
          float h1 = frac(sin(dot(cid2, float2(41.31, 17.77))) * 23758.54), h2 = frac(h1 * 73.1 + 0.3), h3 = frac(h1 * 11.7 + 0.61);
          float fwp = fwidth(p.x) * 1.2 + 1e-3;
          if (h1 < 0.34 && rk != 2) {
            float2 hs = float2(0.6 + 1.6 * h2, 0.5 + 1.1 * h3), cc2 = float2(2.0 + h3 * 7.0, 2.0 + h2 * 9.0);
            float2 dq = abs(cf - cc2) - hs;
            float inP = 1.0 - smoothstep(-fwp, fwp, max(dq.x, dq.y));
            float rim = (1.0 - smoothstep(0.0, 0.07 + fwp, abs(max(dq.x, dq.y)))) ;
            c *= lerp(1.0, h2 < 0.6 ? 0.72 : 1.18, inP * (0.85 + 0.3 * nz.g)); 
            c *= 1.0 - 0.22 * rim;
          }
          
          
          if (rk != 2) {
            float2 tg = float2(29.0, 37.0), tid = floor(p / tg), tf2 = p - tid * tg;
            float t1 = frac(sin(dot(tid, float2(12.71, 91.37))) * 43758.55), t2 = frac(t1 * 57.3 + 0.21), t3 = frac(t1 * 19.9 + 0.77);
            if (t1 < 0.42) {
              bool acr = t2 < 0.5;
              float2 hs2 = acr ? float2(2.0 + 3.5 * t3, 0.45 + 0.25 * t2) : float2(0.45 + 0.25 * t3, 2.0 + 3.5 * t2);
              float2 c3 = float2(6.0 + t3 * 17.0, 6.0 + t2 * 25.0);
              float2 dq2 = abs(tf2 - c3) - hs2;
              float dd = max(dq2.x, dq2.y);
              float inT = 1.0 - smoothstep(-fwp, fwp, dd);
              c *= lerp(1.0, t3 < 0.55 ? 0.66 : 1.2, inT * (0.8 + 0.4 * nz.b));
              c *= 1.0 - 0.25 * (1.0 - smoothstep(0.0, 0.06 + fwp, abs(dd)));
            }
          }
          float2 op = p / 2.3 + 0.17;
          float pool = smoothstep(0.62, 0.82, tNoise.Sample(tNoiseSampler, op).r * 0.7 + tNoise.Sample(tNoiseSampler, op * 2.9).g * 0.4) * (rk == 2 ? 0.3 : oil);
          c *= 1.0 - 0.25 * pool;
        }
        
        
        
        
        
        {
          float2 dcg = p / 8.0, dci = floor(dcg), dcf = dcg - dci;
          float2 dqx = ddx(p), dqy = ddy(p); 
          float e1 = frac(sin(dot(dci, float2(27.17, 61.93))) * 43758.5453), e2 = frac(e1 * 43.7 + 0.13), e3 = frac(e1 * 7.31 + 0.71);
          if (e1 < 0.55) {
            float k = e1 < 0.03 ? 6.0 : floor(e2 * 7.999); if (k > 5.5) k = e1 < 0.03 ? 6.0 : 7.0; 
            float sz = (k > 5.5 && k < 6.5) ? 1.5 : (1.3 + 1.4 * e3); 
            float2 ctr = 0.5 + (float2(e2, e3) - 0.5) * (1.0 - float2(2.0 * sz, 2.0 * sz) / 8.0);
            float2 q = (dcf - ctr) * 8.0; 
            if (e3 < 0.5) { q = q.yx; dqx = dqx.yx; dqy = dqy.yx; }
            if (frac(e1 * 91.1) < 0.5) { q.x = -q.x; dqx.x = -dqx.x; dqy.x = -dqy.x; }
            float2 du = q / float2(sz, 2.0 * sz) + 0.5;
            if (all(((du) > (((float2)(0.0))))) && all(((du) < (((float2)(1.0)))))) {
              float2 cc = float2(gmod(k, 4.0), floor(k / 4.0));
              float2 duv = float2((cc.x + du.x) / 4.0, 1.0 - (cc.y + 1.0 - du.y) / 2.0);
              float2 gs = float2(1.0 / (4.0 * sz), 1.0 / (4.0 * sz));
              float3 dr = tDec.SampleGrad(tDecSampler, duv, dqx * gs, dqy * gs).rgb * 2.0;
              c *= lerp(((float3)(1.0)), dr, 0.9);
              gDecR = clamp(1.0 - dot(dr, ((float3)(0.333))), 0.0, 0.6);
            }
          }
        }
        c *= float3(0.97, 0.99, 1.03); 
        
        
        float adist = length(vWP - cameraPosition);
        c *= lerp(1.0, 0.74, smoothstep(80.0, 600.0, adist)); 
        
        
        c *= lerp(0.8, 1.0, smoothstep(110.0, 260.0, adist)); 
        
        
        
        float tf = smoothstep(240.0, 420.0, adist);
        if (tf > 0.0 && rk != 2) {
          float lane, along, lw, gap; float2 cid;
          if (rk == 0) { float li = floor((ax + 10.8) / 3.6); lane = ax - (li * 3.6 - 9.0); along = p.y; gap = 8.5; cid = float2(li, vRoad.y); lw = 1.0; }
          else { float li = sz < 0.0 ? 0.0 : 1.0; lane = sz - (li < 0.5 ? -2.3 : 2.3); along = p.x; gap = 7.6; cid = float2(li + 20.0, vRoad.z); lw = 0.8; }
          float cell = floor(along / gap), u = along - cell * gap - gap * 0.5;
          float h1 = frac(sin(dot(float3(cid, cell), float3(12.9898, 78.233, 37.719))) * 43758.5453);
          float h2 = frac(h1 * 91.3171 + 0.123);
          
          float dens = (rk == 0 ? 0.5 : 0.32) * lw * (0.55 + 0.9 * tNoise.Sample(tNoiseSampler, float2(along / 260.0, cid.x * 0.13 + cid.y * 0.001)).r);
          if (h1 < dens) {
            float L = h2 < 0.12 ? 3.4 : (h2 > 0.92 ? 3.9 : 2.25), Wd = h2 > 0.92 ? 1.25 : 0.92; 
            float du = abs(u + (h2 - 0.5) * 1.6) - L, dv = abs(lane) - Wd;
            float inside = 1.0 - smoothstep(-0.25, 0.25, max(du, dv));
            float shadowS = 1.0 - smoothstep(-0.3, 0.4, max(du, abs(lane - 0.9) - Wd));
            float hc = frac(h2 * 37.77);
            float3 cc = hc < 0.22 ? float3(0.62, 0.48, 0.12) : hc < 0.42 ? float3(0.55, 0.55, 0.54) : hc < 0.6 ? float3(0.05, 0.05, 0.055)
                    : hc < 0.72 ? float3(0.34, 0.35, 0.36) : hc < 0.8 ? float3(0.36, 0.1, 0.08) : hc < 0.88 ? float3(0.12, 0.17, 0.26) : float3(0.46, 0.45, 0.42);
            if (h2 > 0.92) cc = float3(0.5, 0.52, 0.55); 
            c = lerp(c, c * 0.55, shadowS * tf * 0.8);
            c = lerp(c, cc, inside * tf);
          }
        }
        aR = clamp(nd.b + 0.05 - 0.25 * stain - 0.08 * track, 0.35, 1.0);
        aR = clamp(aR - 0.45 * gDecR, 0.35, 1.0); 
        
        
        
        aR = lerp(aR, 1.0, smoothstep(300.0, 1100.0, adist));
        c *= lerp(1.0, 0.8, smoothstep(700.0, 2200.0, adist));
        float2 nxy = nd.rg * 2.0 - 1.0;
        aN = normalize(float3(nxy, sqrt(max(0.0, 1.0 - dot(nxy, nxy)))));
        return c;

}
};