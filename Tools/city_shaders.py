"""Generic port of the browser city's custom materials (every category's onBeforeCompile, captured by
spiderbench/tools/ue_export/capture_shaders.js into Import/city/shaders/<cat>.json) to Unreal Custom-node HLSL.

The injected GLSL runs per pixel inside one struct (Tools/glsl2hlsl.py conventions) with three.js's built-ins shimmed:
the export baked world transforms in, so modelMatrix = viewMatrix = identity and object / view / world space are all
three.js world space (metres, Y up); the vertex-shader code runs per pixel too (it only fills varyings); the lighting
chunks are dropped (Unreal lights the result). Outputs: base colour, roughness, metalness, emissive, opacity and a
world normal (converted to Unreal axes).

  python -I city_shaders.py [cat ...]   -> Tools/shaders/city/<cat>.hlsl + <cat>.json (inputs), each compiled by dxc
"""
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glsl2hlsl import translate, top_level, split_args, rewrite_calls, balanced

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'Import', 'city', 'shaders')
OUT = os.path.join(HERE, 'shaders', 'city')
DXC = 'C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe'
BS = chr(92)
RESERVED = ['input', 'output', 'pass', 'string', 'sampler', 'register', 'snorm', 'unorm', 'compile', 'namespace',
            'interface', 'asm', 'dword', 'technique', 'globallycoherent', 'export', 'cbuffer',
            'tbuffer', 'packoffset', 'nointerpolation', 'noperspective', 'groupshared', 'static', 'inline', 'unsigned']
OUTS = {'diffuseColor': 'vec4', 'roughnessFactor': 'float', 'metalnessFactor': 'float', 'normal': 'vec3',
        'totalEmissiveRadiance': 'vec3'}

VBUILTIN = {
    'beginnormal_vertex': 'vec3 objectNormal = vec3( normal );',
    'defaultnormal_vertex': 'vec3 transformedNormal = objectNormal;',
    'begin_vertex': 'vec3 transformed = vec3( position );',
    'project_vertex': 'vec4 mvPosition = vec4( transformed, 1.0 );',
    'worldpos_vertex': 'vec4 worldPosition = vec4( transformed, 1.0 );',
}


def fbuiltin(base):
    return {
        'map_fragment': 'diffuseColor *= texture2D( map, vMapUv );' if base.get('map') else '',
        'color_fragment': 'diffuseColor *= vColor;' if base.get('vertexColors') else '',
        'roughnessmap_fragment': 'roughnessFactor = roughness;' + (' roughnessFactor *= texture2D( roughnessMap, vUv ).g;' if base.get('roughnessMap') else ''),
        'metalnessmap_fragment': 'metalnessFactor = metalness;' + (' metalnessFactor *= texture2D( metalnessMap, vUv ).b;' if base.get('metalnessMap') else ''),
        'emissivemap_fragment': 'totalEmissiveRadiance *= texture2D( emissiveMap, vUv ).rgb;' if base.get('emissiveMap') else '',
        'alphamap_fragment': 'diffuseColor.a *= texture2D( alphaMap, vUv ).g;' if base.get('alphaMap') else '',
        'normal_fragment_begin': 'normal = normalize( vNormal ); vec3 nonPerturbedNormal = normal; '
                                 'vec3 geometryNormal = normal; float faceDirection = 1.0;',
    }


def chunks(src, builtin, cut=None):
    """main body of a stubbed shader with the built-in chunks substituted; text after `cut` dropped"""
    pre, main = src.split('void main() {\n//@@main\n', 1)
    main = main.rsplit('}', 1)[0]
    if cut and cut in main:
        main = main[:main.index(cut)]
    main = re.sub(r'#include <(\w+)>', lambda m: builtin.get(m.group(1), ''), main)
    main = re.sub(r'//@@[^\n]*', '', main)
    pre = re.sub(r'#include <\w+>|//@@[^\n]*', '', pre)
    return pre, main


def decls(pre):
    """(preprocessor lines, declaration text) of a stub's global section"""
    pp = [l for l in pre.splitlines() if l.strip().startswith('#')]
    body = '\n'.join(l for l in pre.splitlines() if not l.strip().startswith('#'))
    return pp, body


def demat(s):
    s = re.sub(r'\bmat3\(\s*(modelMatrix|viewMatrix|modelViewMatrix|normalMatrix)\s*\)\s*\*\s*', '', s)
    s = re.sub(r'\b(modelMatrix|viewMatrix|modelViewMatrix|normalMatrix|projectionMatrix)\s*\*\s*', '', s)
    s = re.sub(r'\b(modelMatrix|viewMatrix|modelViewMatrix|normalMatrix|projectionMatrix)\b', '0.0', s)
    s = re.sub(r'gl_(Position|PointSize)\s*=[^;]*;', '', s)
    s = re.sub(r'ReflectedLight reflectedLight = [^;]*;', '', s)
    s = re.sub(r'\bgl_FragCoord\b', 'fragCoord', s)
    s = re.sub(r"\bmat4\b", "float4x4", s)
    s = re.sub(r"\bmat3\b", "float3x3", s)
    for w in RESERVED:
        s = re.sub(r'\b%s\b' % w, w + '_', s)
    s = re.sub(r'\bdiscard\s*;', '{ _discard = 1.0; return float3(0, 0, 0); }', s)
    return s


def matmul(s, mats):
    """GLSL M * v (M a matrix constructor or a matrix variable) -> mul(v, M)"""
    i = 0
    alt = '|'.join(map(re.escape, mats or ['@@none']))
    pat = re.compile('(float[234]x[234]' + BS + 's*' + BS + '(|' + BS + 'b(?:' + alt + ')' + BS + 'b)')
    while True:
        m = pat.search(s, i)
        if not m:
            return s
        a = m.start()
        b = balanced(s, m.end() - 1) + 1 if m.group(0).endswith('(') else m.end()
        k = b
        while k < len(s) and s[k] in ' ' + chr(9):
            k += 1
        if k >= len(s) or s[k] != '*' or s[k + 1:k + 2] == '=':
            i = b
            continue
        k += 1
        while s[k] in ' ' + chr(9):
            k += 1
        if s[k] == '(':
            e = balanced(s, k) + 1
        else:
            mm = re.match(r'[' + BS + 'w.]+', s[k:])
            e = k + mm.end()
            if e < len(s) and s[e] == '(':
                e = balanced(s, e) + 1
                mm2 = re.match(r'[' + BS + 'w.]*', s[e:])
                e += mm2.end()
        s = s[:a] + 'mul(%s, %s)' % (s[k:e], s[a:b]) + s[e:]
        i = a + 4


def hlsl_value(typ, v):
    if v is None:
        return None
    if isinstance(v, (int, float)):
        return '%r' % float(v) if typ.startswith('float') or typ == 'float' else str(int(v))
    if isinstance(v, list) and all(isinstance(x, (int, float)) for x in v):
        if re.match(r'float[234]x[234]$', typ):
            return '%s(%s)' % (typ, ', '.join('%r' % float(x) for x in v))
        n = {'float2': 2, 'float3': 3, 'float4': 4}.get(typ)
        if n:
            return '%s(%s)' % (typ, ', '.join('%r' % float(x) for x in (v + [0, 0, 0, 0])[:n]))
    return None


def build(d):
    base, uni = d['base'], d['uniforms']
    vpre, vmain = chunks(demat(d['vertex']), VBUILTIN)
    fpre, fmain = chunks(demat(d['fragment']), fbuiltin(base), cut='#include <lights_physical_fragment>')
    vpp, vdecl = decls(vpre)
    fpp, fdecl = decls(fpre)
    # vertex + fragment declarations as one global section (duplicates removed), mains as methods
    vmain = re.sub(r'\b(float|vec[234])\s+(%s)\s*=' % '|'.join(OUTS), r'\2 =', vmain)
    for k in OUTS:
        fmain = re.sub(r'\b(float|vec[234])\s+%s\s*=' % k, k + ' =', fmain)
    fmain = fmain.replace('vec4 diffuseColor = vec4( diffuse, opacity );', 'diffuseColor = vec4( diffuse, opacity );')
    fmain = fmain.replace('vec3 totalEmissiveRadiance = emissive;', 'totalEmissiveRadiance = emissive;')
    glsl = vdecl + '\n' + fdecl + '\n'
    glsl += ('void vmain() {\n vec3 position = WPOS; vec3 normal = WN; vec2 uv = UV0; vec4 color = VC;\n' + vmain +
             '\n}\nvec3 fmain() {\n' + 'diffuseColor = vec4(1.0); roughnessFactor = 1.0; metalnessFactor = 0.0; '
             'normal = vNormal; totalEmissiveRadiance = vec3(0.0);\n' + fmain + '\n return diffuseColor.rgb;\n}\n')
    textures = {}
    if base.get('map'):
        textures['map'] = base['map']
    for k in ('emissiveMap', 'roughnessMap', 'metalnessMap', 'alphaMap'):
        if base.get(k):
            textures[k] = base[k]
    for k, v in uni.items():
        if isinstance(v, dict) and 'tex' in v:
            textures[k] = v
    for typ, k in re.findall(r'uniform' + BS + 's+(?:highp' + BS + 's+|mediump' + BS + 's+|lowp' + BS + 's+)?(sampler2DArray|sampler2D)' + BS + 's+(' + BS + 'w+)', d['vertex'] + d['fragment']):
        if k not in textures:
            textures[k] = {'tex': None, 'array': typ == 'sampler2DArray', 'layers': 1, 'srgb': False, 'repeat': True}
    t = translate(glsl, list(textures), {k for k, v in textures.items() if v['array']})
    structs, globs, funcs = top_level(t)
    members, inits, seen = [], [], set()

    def member(typ, name, arr=''):
        if name in seen:
            return
        seen.add(name)
        members.append('%s %s%s;' % (typ, name, arr))

    attrs = []
    for g in globs:
        q = set(re.findall(r'\b(uniform|varying|attribute|const|flat|highp|mediump|lowp|in|out|centroid)\b', g))
        g2 = re.sub(r'\b(uniform|varying|attribute|const|flat|smooth|highp|mediump|lowp|in|out|centroid|invariant)\b',
                    '', g).strip()
        if not g2 or g2.startswith('precision') or re.match(r'(sampler|usampler|isampler)', g2) or g2 == ';':
            continue
        m = re.match(r'([\w]+)\s+(.*);$', g2, re.S)
        if not m:
            continue
        typ, rest = m.group(1), m.group(2)
        for part in split_args(rest):
            if not part:
                continue
            name, _, init = part.partition('=')
            name = name.strip()
            am = re.match(r'(\w+)\s*\[\s*(\w+)\s*\]', name)
            if am:   # const array: element-wise init
                nm, n = am.group(1), am.group(2)
                member(typ, nm, '[%s]' % n)
                if not init and 'uniform' in q and isinstance(uni.get(nm), list):
                    for i, x in enumerate(uni[nm]):
                        hv = hlsl_value(typ, x)
                        if hv is not None:
                            inits.append('%s[%d] = %s;' % (nm, i, hv))
                if init:
                    inner = init.strip()
                    inner = inner[inner.index('(') + 1:inner.rindex(')')]
                    for i, x in enumerate(split_args(inner)):
                        inits.append('%s[%d] = %s;' % (nm, i, x))
                continue
            member(typ, name)
            if init.strip():
                inits.append('%s = %s;' % (name, init.strip()))
            elif 'uniform' in q:
                v = hlsl_value(typ, uni.get(name))
                if v is not None:
                    inits.append('%s = %s;' % (name, v))
            if 'attribute' in q:
                attrs.append((name, typ))
    for typ, name in (('float3', 'WPOS'), ('float3', 'WN'), ('float2', 'UV0'), ('float4', 'VC'), ('float3', 'cameraPosition'),
                      ('float2', 'vUv'), ('float2', 'vMapUv'), ('float2', 'vEmissiveMapUv'), ('float2', 'vRoughnessMapUv'), ('float2', 'vMetalnessMapUv'), ('float2', 'vAlphaMapUv'), ('float4', 'vColor'), ('float3', 'vNormal'),
                      ('float3', 'vViewPosition'), ('float4', 'fragCoord'), ('float3', 'diffuse'), ('float', 'opacity'),
                      ('float', 'roughness'), ('float', 'metalness'), ('float3', 'emissive'), ('float4', 'diffuseColor'),
                      ('float', 'roughnessFactor'), ('float', 'metalnessFactor'), ('float3', 'normal'),
                      ('float3', 'totalEmissiveRadiance'), ('float', '_discard')):
        member(typ, name)
    zero = []
    for mm in members:
        mt = re.match(r'(' + BS + 'w+) (' + BS + 'w+)(' + BS + '[(' + BS + 'w+)' + BS + '])?;', mm)
        if mt and not mt.group(3):
            zero.append('%s = (%s)0;' % (mt.group(2), mt.group(1)))
        elif mt:
            zero.append('for (int zi_%s = 0; zi_%s < %s; zi_%s++) %s[zi_%s] = (%s)0;' % ((mt.group(2),) * 2 + (mt.group(3)[1:-1],) + (mt.group(2),) * 3 + (mt.group(1),)))
    inits[:0] = zero
    c, e = base['color'], base['emissive']
    inits += ['diffuse = float3(%r, %r, %r);' % tuple(map(float, c)), 'opacity = %r;' % float(base['opacity']),
              'roughness = %r;' % float(base['roughness']), 'metalness = %r;' % float(base['metalness']),
              'emissive = float3(%r, %r, %r);' % tuple(map(float, e)), 'fragCoord = float4(0, 0, 0.5, 1);']
    # methods that sample textures take TEXP (transitively); vmain / fmain always do
    tex = {f[0] for f in funcs if any(re.search(r'\b%s\.' % re.escape(x), f[1]) for x in textures)} | {'vmain', 'fmain'}
    while True:
        add = {f[0] for f in funcs if f[0] not in tex and any(re.search(r'\b%s\s*\(' % re.escape(x), f[1]) for x in tex)}
        if not add:
            break
        tex |= add
    mats = [mm.split()[1].rstrip(';') for mm in members if re.match(r'float[234]x[234] ', mm)]
    out = []
    for fname, text in funcs:
        text = re.sub(r'(?<![' + BS + 'w.])(float[234]?|int|float[234]x[234]|bool)' + BS + 's+(' + BS + 'w+)' + BS + 's*;', lambda m: '%s %s = (%s)0;' % (m.group(1), m.group(2), m.group(1)), text)
        text = matmul(text, mats + re.findall(r'float[234]x[234]' + BS + 's+(' + BS + 'w+)' + BS + 's*=', text))
        if fname in tex and textures:
            text = re.sub(r'(\b%s\s*\()([^)]*)\)' % re.escape(fname),
                          lambda m: m.group(1) + (m.group(2).strip() + ', ' if m.group(2).strip() else '') + 'TEXP)', text, count=1)
        head, body = text[:text.index('{')], text[text.index('{'):]
        for callee in tex:
            if textures:
                body = rewrite_calls(body, callee, lambda a, c=callee: 'ZQZ%s(%s)' % (c, ', '.join([x for x in a if x] + ['TEXA'])))
        out.append(head + body.replace('ZQZ', ''))
    tp = ', '.join('%s %s, SamplerState %sSampler' % ('Texture2DArray' if v['array'] else 'Texture2D', k, k) for k, v in textures.items())
    ta = ', '.join('%s, %sSampler' % (k, k) for k in textures)
    defs = ['#define %s %s' % (k, v) for k, v in d.get('defines', {}).items()]
    if base.get('vertexColors'):
        defs.append('#define USE_COLOR')
    if base.get('map'):
        defs.append('#define USE_MAP')
    pp = [l for l in vpp + fpp if l.strip().startswith('#define')]
    code = '\n'.join(['#define TEXP ' + tp, '#define TEXA ' + ta, '#define PI 3.141592653589793',
                      '#define PI2 6.283185307179586', '#define HALF_PI 1.5707963267948966',
                      '#define RECIPROCAL_PI 0.3183098861837907', '#define EPSILON 1e-6'] + defs + pp + structs +
                     ['struct SB_city {'] + ['  ' + m for m in members] + [HELPERS, 'void initG() { %s }' % ' '.join(inits)] +
                     out + ['};'])
    return code, textures, attrs


HELPERS = '''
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
'''


def packing(attrs_sizes, used):
    """UV channel expressions for each attribute (export_city.js: names sorted, two floats per channel from UV1)"""
    names = sorted(n for n in attrs_sizes if n not in ('position', 'normal', 'uv', 'color'))
    keep, n = [], 0
    for nm in names:
        n += attrs_sizes[nm]
        if n <= 14:
            keep.append(nm)
    flat, expr = [], {}
    for nm in keep:
        for k in range(attrs_sizes[nm]):
            flat.append((nm, k))
    comps = []
    for i, _ in enumerate(flat):
        comps.append('U%d.%s' % (1 + i // 2, 'xy'[i % 2]))
    i = 0
    for nm in keep:
        sz = attrs_sizes[nm]
        cs = comps[i:i + sz]
        i += sz
        expr[nm] = cs[0] if sz == 1 else 'float%d(%s)' % (sz, ', '.join(cs))
    channels = (len(flat) + 1) // 2
    return expr, channels


MAIN = '''
float3 t_wp = float3(WP.x, WP.z, WP.y) / 100.0;
float3 t_cp = float3(CP.x, CP.z, CP.y) / 100.0;
float3 t_n = normalize(float3(N.x, N.z, N.y));
SB_city G;
G.initG();
G.WPOS = t_wp; G.WN = t_n; G.UV0 = UV0; G.VC = VC; G.cameraPosition = t_cp;
G.vUv = UV0; G.vMapUv = UV0; G.vEmissiveMapUv = UV0; G.vRoughnessMapUv = UV0; G.vMetalnessMapUv = UV0; G.vAlphaMapUv = UV0; G.vColor = VC; G.vNormal = t_n; G.vViewPosition = t_cp - t_wp;
%s
G.vmain(%s);
float3 c = G.fmain(%s);
Rough = saturate(G.roughnessFactor); Metal = saturate(G.metalnessFactor); Emis = max(G.totalEmissiveRadiance, 0.0);
Alpha = G._discard > 0.5 ? 0.0 : G.diffuseColor.a;
float3 n = normalize(G.normal); WN = float3(n.x, n.z, n.y);
return max(c, 0.0);
'''


def wrapper(code, textures, attrs, attr_sizes):
    expr, channels = packing(attr_sizes, attrs)
    sets = '\n'.join('G.%s = %s;' % (nm, expr[nm]) for nm, _ in attrs if nm in expr)
    ta = 'TEXA' if textures else ''
    return code + '\n' + MAIN % (sets, ta, ta), channels


def dxc_check(cat, body, textures, channels):
    ins = ['float2 UV0', 'float4 VC', 'float3 WP', 'float3 CP', 'float3 N', 'float Time'] + \
          ['float2 U%d' % i for i in range(1, channels + 1)]
    tp = ['%s %s, SamplerState %sSampler' % ('Texture2DArray' if v['array'] else 'Texture2D', k, k) for k, v in textures.items()]
    glob = '\n'.join('%s %s; SamplerState %sSampler;' % ('Texture2DArray' if v['array'] else 'Texture2D', k, k) for k, v in textures.items())
    src = glob + '\nfloat3 CustomExpr(%s, out float Rough, out float Metal, out float3 Emis, out float Alpha, out float3 WN) {\n%s\n}\n' % (
        ', '.join(ins + tp), body)
    args = ['i.uv', 'i.c', 'i.p.xyz', 'float3(0, 0, 0)', 'float3(0, 0, 1)', '0.0'] + ['i.uv'] * channels + \
           ['%s, %sSampler' % (k, k) for k in textures]
    src += ('struct PSIn { float4 p : SV_Position; float2 uv : TEXCOORD0; float4 c : COLOR0; };\n'
            'float4 main(PSIn i) : SV_Target { float r, m, a; float3 e, wn; float3 c = CustomExpr(%s, r, m, e, a, wn); '
            'return float4(c + e + wn, r + m + a); }\n'
            'RWByteAddressBuffer OutBuf;\n'
            '[numthreads(8, 8, 1)] void mainCS(uint3 tid : SV_DispatchThreadID) { '
            'PSIn i; i.p = float4(tid, 1); i.uv = tid.xy * 0.01; i.c = float4(1, 1, 1, 1); '
            'float r, m, a; float3 e, wn; float3 c = CustomExpr(%s, r, m, e, a, wn); '
            'if (a < -999.0) OutBuf.Store(0, asuint(c.x + r + m + e.x + wn.x)); }\n') % (', '.join(args), ', '.join(args))
    f = os.path.join(OUT, cat + '_check.hlsl')
    open(f, 'w').write(src)
    p = subprocess.run([DXC, '-T', 'ps_6_0', '-E', 'main', '-HV', '2021', '-nologo', f, '-Fo', os.devnull],
                       capture_output=True, text=True)
    p2 = subprocess.run([DXC, '-T', 'cs_6_6', '-E', 'mainCS', '-HV', '2021', '-nologo', f, '-Fo', os.devnull],
                        capture_output=True, text=True)
    errs = [l for l in (p.stdout + p.stderr + p2.stdout + p2.stderr).splitlines() if 'error' in l]
    return (p.returncode == 0 and p2.returncode == 0), errs


def main():
    os.makedirs(OUT, exist_ok=True)
    cats = sys.argv[1:] or sorted(f[:-5] for f in os.listdir(SRC) if f.endswith('.json') and ' ' not in f)
    ok_all = []
    for cat in cats:
        d = json.load(open(os.path.join(SRC, cat + '.json')))
        if re.search(r'\bdiscard\b', d.get('fragment', '')):
            d['base']['alphaTest'] = max(float(d['base'].get('alphaTest') or 0), 0.33)
        try:
            code, textures, attrs = build(d)
            body, channels = wrapper(code, textures, attrs, d['attrs'])
        except Exception as e:
            print('%-24s TRANSLATE FAIL %s' % (cat, e))
            continue
        ok, errs = dxc_check(cat, body, textures, channels)
        open(os.path.join(OUT, cat + '.hlsl'), 'w').write(body)
        json.dump({'cat': cat, 'textures': textures, 'channels': channels, 'base': d['base'], 'ok': ok},
                  open(os.path.join(OUT, cat + '.json'), 'w'), indent=1)
        print('%-24s %s  tex=%d uv=%d %s' % (cat, 'OK  ' if ok else 'FAIL', len(textures), channels,
                                             (errs[0][-160:] if errs else '')))
        if ok:
            ok_all.append(cat)
    print('ok:', len(ok_all), '/', len(cats))


if __name__ == '__main__':
    main()
