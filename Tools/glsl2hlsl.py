"""Translates the browser city's GLSL shader chunks (spiderbench/src/world/facade.js, ground.js) into HLSL for
Unreal Custom nodes (Tools/city_materials.py).

Every global function becomes a method of one struct and every GLSL global (varyings, uniforms, mutable globals)
becomes a struct member, so the whole shader lives inside a single Custom node body. Methods that sample textures
take the texture objects through the TEXP / TEXA macros (Custom-node texture inputs are function parameters, not
globals).

  python glsl2hlsl.py            -> writes Tools/shaders/{facade,asphalt,sidewalk}.hlsl
"""
import os
import re

ROOT = 'C:/Users/ASUS/spiderbench/src/world/'
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'shaders')

RENAME = {'point': 'pt_', 'line': 'ln_', 'sample': 'smp_', 'vector': 'vec_', 'matrix': 'mtx_', 'half': 'hlf_',
          'linear': 'lin_', 'precise': 'prc_', 'shared': 'shd_', 'triangle': 'tri_', 'centroid': 'ctr_'}


def balanced(s, i):
    """index of the ')' matching the '(' at s[i]"""
    d = 0
    for j in range(i, len(s)):
        if s[j] == '(':
            d += 1
        elif s[j] == ')':
            d -= 1
            if d == 0:
                return j
    raise ValueError('unbalanced at %d' % i)


def split_args(a):
    out, d, cur = [], 0, ''
    for ch in a:
        if ch in '([':
            d += 1
        elif ch in ')]':
            d -= 1
        if ch == ',' and d == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
    out.append(cur)
    return [x.strip() for x in out]


def rewrite_calls(s, name, fn):
    """replace every call name(args) with fn(list_of_args) (innermost first by repeating)"""
    pat = re.compile(r'(?<![\w.])' + re.escape(name) + r'\s*\(')
    while True:
        changed = False
        for m in reversed(list(pat.finditer(s))):
            i = m.end() - 1
            j = balanced(s, i)
            args = split_args(s[i + 1:j])
            rep = fn(args)
            if rep is None:
                continue
            s = s[:m.start()] + rep + s[j + 1:]
            changed = True
            break
        if not changed:
            return s


def translate(src, textures, arrays):
    s = src
    s = re.sub(r'//[^\n]*', '', s)                      # comments
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
    for k, v in RENAME.items():
        s = re.sub(r'\b%s\b' % k, v, s)
    s = re.sub(r'\bvec([234])\b', r'float\1', s)
    s = re.sub(r'\bivec([234])\b', r'int\1', s)
    s = re.sub(r'\bmat2\b', 'float2x2', s)
    s = re.sub(r'\bmix\s*\(', 'lerp(', s)
    s = re.sub(r'\bfract\s*\(', 'frac(', s)
    s = re.sub(r'\bmod\s*\(', 'gmod(', s)
    s = re.sub(r'\bdFdx\s*\(', 'ddx(', s)
    s = re.sub(r'\bdFdy\s*\(', 'ddy(', s)
    s = re.sub(r'\binversesqrt\s*\(', 'rsqrt(', s)
    s = re.sub(r'\btexture2D\s*\(', 'texture(', s)
    s = re.sub(r'\bint\s*\(', '(int)(', s)
    # single-argument vector constructors -> casts
    for n in ('float2', 'float3', 'float4'):
        s = rewrite_calls(s, n, lambda a, n=n: '((%s)(%s))' % (n, a[0]) if len(a) == 1 else None)
    # 2-argument atan
    s = rewrite_calls(s, 'atan', lambda a: 'atan2(%s, %s)' % (a[0], a[1]) if len(a) == 2 else None)
    s = rewrite_calls(s, 'greaterThan', lambda a: '((%s) > (%s))' % (a[0], a[1]))
    s = rewrite_calls(s, 'lessThan', lambda a: '((%s) < (%s))' % (a[0], a[1]))
    # texture sampling: T.SampleX(TSampler, ...)
    def samp(kind):
        def f(a):
            t = a[0]
            rest = ', '.join(a[1:])
            return '%s.%s(%sSampler, %s)' % (t, kind, t, rest)
        return f
    s = rewrite_calls(s, 'textureGrad', samp('SampleGrad'))
    s = rewrite_calls(s, 'textureLod', samp('SampleLevel'))
    s = rewrite_calls(s, 'texture', samp('Sample'))
    # mat2 R * v  ->  mul(v, R)   (GLSL column-major constructor == HLSL row-major with the operands swapped)
    s = re.sub(r'\bR \* ([A-Za-z_][\w.]*)', r'mul(\1, R)', s)
    s = re.sub(r'\bSurf (\w+);', r'Surf \1 = (Surf)0;', s)
    return s


def top_level(s):
    """split translated source into (struct Surf text, global decls, functions[(name, text)])"""
    i, n = 0, len(s)
    structs, globals_, funcs = [], [], []
    while i < n:
        while i < n and s[i] in ' \t\r\n':
            i += 1
        if i >= n:
            break
        if s.startswith('struct', i):
            j = s.index('};', i) + 2
            structs.append(s[i:j])
            i = j
            continue
        semi = s.find(';', i)
        brace = s.find('{', i)
        if brace != -1 and (semi == -1 or brace < semi):      # function
            d, j = 0, brace
            while True:
                if s[j] == '{':
                    d += 1
                elif s[j] == '}':
                    d -= 1
                    if d == 0:
                        break
                j += 1
            text = s[i:j + 1]
            name = re.match(r'\s*[\w<>]+\s+(\w+)\s*\(', text).group(1)
            funcs.append((name, text))
            i = j + 1
        else:
            globals_.append(s[i:semi + 1])
            i = semi + 1
    return structs, globals_, funcs


def build(name, src, textures, arrays, varyings, prelude=''):
    t = translate(src, textures, arrays)
    structs, globs, funcs = top_level(t)
    members, inits = [], []
    for g in globs:
        g = re.sub(r'\b(uniform|varying|flat|highp|mediump|lowp|precision)\b', '', g).strip()
        if not g or g.startswith('float;') or 'sampler' in g:
            continue
        m = re.match(r'(\w+)\s+(.*);$', g, re.S)
        typ, rest = m.group(1), m.group(2)
        for part in split_args(rest):
            if '=' in part:
                v, e = part.split('=', 1)
                members.append('%s %s;' % (typ, v.strip()))
                inits.append('%s = %s;' % (v.strip(), e.strip()))
            else:
                members.append('%s %s;' % (typ, part.strip()))
    for v in varyings:
        if not any(re.search(r'\b%s;' % re.escape(v.split()[1]), mm) for mm in members):
            members.append(v + ';')
    # methods that touch textures (transitively) take TEXP / TEXA
    names = [f[0] for f in funcs]
    tex = {f[0] for f in funcs if any(re.search(r'\b%s\.' % re.escape(x), f[1]) for x in textures)}
    while True:
        add = {f[0] for f in funcs if f[0] not in tex and any(re.search(r'\b%s\s*\(' % re.escape(x), f[1]) for x in tex)}
        if not add:
            break
        tex |= add
    out_funcs = []
    for fname, text in funcs:
        if fname in tex:
            text = re.sub(r'(\b%s\s*\()([^)]*)\)' % re.escape(fname), lambda m: m.group(1) + (m.group(2).strip() + ', ' if m.group(2).strip() else '') + 'TEXP)', text, count=1)
        for callee in tex:
            def addarg(a, callee=callee):
                return 'ZQZ%s(%s)' % (callee, ', '.join([x for x in a if x] + ['TEXA']))   # ZQZ marks done (no re-match)
            body_start = text.index('{')
            head, body = text[:body_start], text[body_start:]
            body = rewrite_calls(body, callee, addarg)
            text = head + body
        text = text.replace('ZQZ', '')
        out_funcs.append(text)
    helpers = '''
float gmod(float x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float y) { return x - y * floor(x / y); }
float2 gmod(float2 x, float2 y) { return x - y * floor(x / y); }
float3 gmod(float3 x, float y) { return x - y * floor(x / y); }
'''
    tp = ', '.join('%s %s, SamplerState %sSampler' % ('Texture2DArray' if x in arrays else 'Texture2D', x, x) for x in textures)
    ta = ', '.join('%s, %sSampler' % (x, x) for x in textures)
    body = ['#define TEXP ' + tp, '#define TEXA ' + ta]
    body += structs
    body.append('struct SB_%s {' % name)
    body += ['  ' + m for m in members]
    body.append(helpers)
    body.append('void initG() { %s }' % ' '.join(inits))
    body += out_funcs
    body.append('};')
    return prelude + '\n'.join(body)


def extract(path, start, end):
    s = open(path, encoding='utf-8').read()
    i = s.index(start) + len(start)
    j = s.index(end, i)
    return s[i:j]


def main():
    os.makedirs(OUT, exist_ok=True)
    W = 'float3 vWPos; float3 vWN; float3 cameraPosition; float2 vFac; float4 vF; float4 vS; float4 vW; float4 vX; float3 vTint'
    fac = extract(ROOT + 'facade.js', 'const FRAG_DECL = /* glsl */`', '`;')
    fac = fac.replace('uniform float uInteriorGain; uniform float uShopGain; uniform float uNightK; uniform float uDnTime;',
                      'float uInteriorGain; float uShopGain; float uNightK; float uDnTime;')
    code = build('facade', fac, ['tWallC', 'tWallN', 'tWallH', 'tDetail', 'tInterior', 'tSigns', 'tNoise'],
                 {'tWallC', 'tWallN', 'tWallH'}, ['float3 cameraPosition'])
    open(os.path.join(OUT, 'facade.hlsl'), 'w').write(code)

    asp = extract(ROOT + 'ground.js', "sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>",
                  "      }`)")
    asp = asp.replace('varying vec3 vWP; varying vec3 vRoad;', 'vec3 vWP; vec3 vRoad;') + '\n}'
    code = build('asphalt', asp, ['tCol', 'tNrm', 'tMacro', 'tNoise', 'tDec'], set(), ['float3 cameraPosition'])
    open(os.path.join(OUT, 'asphalt.hlsl'), 'w').write(code)

    g = open(ROOT + 'ground.js', encoding='utf-8').read()
    k = g.index('export function createSidewalkMaterial')
    walk = extract_from(g, k, "`#include <common>", "      }`)") + '\n}'
    code = build('sidewalk', walk, ['tCol', 'tNrm', 'tNoise', 'tCurb'], set(), ['float3 cameraPosition'])
    open(os.path.join(OUT, 'sidewalk.hlsl'), 'w').write(code)
    print('wrote', os.listdir(OUT))


def extract_from(s, k, start, end):
    i = s.index(start, k) + len(start)
    return s[i:s.index(end, i)]


if __name__ == '__main__':
    main()
