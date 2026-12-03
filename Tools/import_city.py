# Imports the browser city export (Import/city: <category>/*.glb + manifest.json, from
# spiderbench/tools/ue_export/export_city.js) into /Game/City, one Nanite static mesh per tile and category, and
# gives every category a material:
#   - facades: M_Facade (wall colour per material layer x tint, window grid from the exported floor / bay / window sizes)
#   - the rest: M_CityVC / M_CityTex / M_CityUnlit instances with the browser material's colour, texture, roughness
# Collision is the render mesh itself (complex-as-simple), so web traces and the player hit the real buildings.
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_city.py
import json
import os
import unreal

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Import', 'city')
DST = '/Game/City'
MAT = DST + '/Materials'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()


def log(m):
    unreal.log_warning('SB_CITY ' + m)


# ------------------------------------------------------------------ materials
def new_material(name, unlit=False):
    path = MAT + '/' + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())
    if unlit:
        m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    return m


def expr(m, cls, x, y):
    return mel.create_material_expression(m, cls, x, y)


def param_vec(m, name, val, x, y):
    e = expr(m, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', unreal.LinearColor(*val))
    return e


def param_scalar(m, name, val, x, y):
    e = expr(m, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', val)
    return e


def city_material(name, textured, unlit):
    m = new_material(name, unlit)
    vc = expr(m, unreal.MaterialExpressionVertexColor, -800, 0)
    tint = param_vec(m, 'Tint', (1, 1, 1, 1), -800, 200)
    mul = expr(m, unreal.MaterialExpressionMultiply, -500, 100)
    mel.connect_material_expressions(vc, '', mul, 'A')
    mel.connect_material_expressions(tint, '', mul, 'B')
    col = mul
    if textured:
        tex = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, 400)
        tex.set_editor_property('parameter_name', 'Tex')
        mul2 = expr(m, unreal.MaterialExpressionMultiply, -300, 200)
        mel.connect_material_expressions(mul, '', mul2, 'A')
        mel.connect_material_expressions(tex, 'RGB', mul2, 'B')
        col = mul2
    if unlit:
        mel.connect_material_property(col, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        mel.connect_material_property(col, '', unreal.MaterialProperty.MP_BASE_COLOR)
        mel.connect_material_property(param_scalar(m, 'Roughness', 0.8, -400, 500), '', unreal.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(param_scalar(m, 'Metallic', 0.0, -400, 600), '', unreal.MaterialProperty.MP_METALLIC)
        em = expr(m, unreal.MaterialExpressionMultiply, -300, 700)
        mel.connect_material_expressions(param_vec(m, 'Emissive', (0, 0, 0, 1), -600, 700), '', em, 'A')
        mel.connect_material_expressions(col, '', em, 'B')
        mel.connect_material_property(em, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


FACADE_HLSL = r'''
// Facade v1 (port of facade.js, first pass): wall colour per material layer x tint, window grid from the exported
// floor height / bay width / window size, ground-floor band, lit windows at random. Inputs (TEXCOORD layout:
// tools/ue_export/export_city.js FACADE_PACK): UV0 (u along the wall m, v height m), F (floorH, bayW, winW, winH),
// S (layer code, seed, gH, style), W (faceW, topY, baseY, margin), Tint (vertex colour * 2), Nrm (world normal).
float Lw = fmod(S.x, 16.0);
float seed = S.y;
float style = floor(S.w + 0.01);
static const float3 PAL[16] = {
  float3(0.46,0.20,0.15), float3(0.36,0.24,0.18), float3(0.70,0.60,0.45), float3(0.80,0.74,0.62),
  float3(0.55,0.54,0.52), float3(0.30,0.32,0.34), float3(0.50,0.48,0.47), float3(0.82,0.80,0.76),
  float3(0.28,0.28,0.29), float3(0.42,0.40,0.37), float3(0.55,0.55,0.56), float3(0.62,0.55,0.48),
  float3(0.30,0.40,0.26), float3(0.64,0.40,0.28), float3(0.78,0.74,0.66), float3(0.50,0.22,0.16) };
float3 wall = PAL[(int)clamp(Lw, 0.0, 15.0)] * Tint;
if (Nrm.z > 0.5 || style < 0.5 || F.x < 0.5) { Rough = 0.85; Glow = 0; return wall; }   // roofs, blank walls
float u = UV0.x, y = UV0.y - W.z;                     // height above this mass's base
float gH = S.z;
if (gH > 0.5 && y < gH) {                              // ground floor: storefront glass band
  float sx = frac(u / max(F.y * 1.5, 1.0));
  float glass = step(0.08, sx) * step(sx, 0.92) * step(0.4, y) * step(y, gH - 0.6);
  Rough = lerp(0.85, 0.1, glass);
  float lit = step(0.35, frac(sin(floor(u / max(F.y * 1.5, 1.0)) * 12.9898 + seed) * 43758.5453));
  Glow = glass * lit * 3.0;
  return lerp(wall * 0.8, float3(0.06, 0.07, 0.08), glass);
}
float fy = frac((y - gH) / F.x), fx = frac(u / F.y);
float cy = floor((y - gH) / F.x), cx = floor(u / F.y);
float curtain = step(1.5, style) * step(style, 2.5) + step(2.5, style) * step(style, 3.5) * step(0.5, fy);
float hw = (curtain > 0.5 ? 0.96 : F.z) * 0.5, hh = (curtain > 0.5 ? 0.92 : F.w) * 0.5;
float win = step(abs(fx - 0.5), hw) * step(abs(fy - 0.55), hh);
float h = frac(sin(dot(float2(cx, cy) + seed, float2(12.9898, 78.233))) * 43758.5453);
float3 glassCol = lerp(float3(0.05, 0.06, 0.08), float3(0.20, 0.26, 0.32), h * 0.5);
Rough = lerp(0.85, 0.08, win);
Glow = win * step(0.82, h) * 2.0;
return lerp(wall, glassCol, win);
'''


def facade_material():
    m = new_material('M_Facade')
    custom = expr(m, unreal.MaterialExpressionCustom, -500, 0)
    custom.set_editor_property('code', FACADE_HLSL)
    custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    names = ['UV0', 'F', 'S', 'W', 'Tint', 'Nrm']
    ins = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n)
        ins.append(ci)
    custom.set_editor_property('inputs', ins)
    outs = []
    for n in ('Rough', 'Glow'):
        o = unreal.CustomOutput()
        o.set_editor_property('output_name', n)
        o.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        outs.append(o)
    custom.set_editor_property('additional_outputs', outs)

    def uv(i, x, y):
        t = expr(m, unreal.MaterialExpressionTextureCoordinate, x, y)
        t.set_editor_property('coordinate_index', i)
        return t

    def append(a, b, x, y):
        e = expr(m, unreal.MaterialExpressionAppendVector, x, y)
        mel.connect_material_expressions(a, '', e, 'A')
        mel.connect_material_expressions(b, '', e, 'B')
        return e

    F = append(uv(1, -1200, 100), uv(2, -1200, 160), -1000, 120)
    S = append(uv(3, -1200, 220), uv(4, -1200, 280), -1000, 240)
    W = append(uv(5, -1200, 340), uv(6, -1200, 400), -1000, 360)
    vc = expr(m, unreal.MaterialExpressionVertexColor, -1200, 480)
    tint = expr(m, unreal.MaterialExpressionMultiply, -1000, 480)
    mel.connect_material_expressions(vc, '', tint, 'A')
    two = expr(m, unreal.MaterialExpressionConstant, -1200, 560)
    two.set_editor_property('r', 2.0)
    mel.connect_material_expressions(two, '', tint, 'B')
    nrm = expr(m, unreal.MaterialExpressionVertexNormalWS, -1200, 620)
    for name, src in zip(names, [uv(0, -1200, 40), F, S, W, tint, nrm]):
        mel.connect_material_expressions(src, '', custom, name)
    mel.connect_material_property(custom, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(custom, 'Rough', unreal.MaterialProperty.MP_ROUGHNESS)
    glow = expr(m, unreal.MaterialExpressionMultiply, -200, 200)
    mel.connect_material_expressions(custom, 'Glow', glow, 'A')
    mel.connect_material_expressions(param_vec(m, 'WindowLight', (1.0, 0.82, 0.55, 1), -400, 300), '', glow, 'B')
    mel.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


def import_textures(manifest):
    out = {}
    for cat, c in manifest['categories'].items():
        if not c.get('texture'):
            continue
        f = os.path.join(SRC, c['texture'])
        if not os.path.exists(f):
            continue
        t = unreal.AssetImportTask()
        t.filename = f
        t.destination_path = DST + '/Textures'
        t.automated = True
        t.save = True
        t.replace_existing = True
        at.import_asset_tasks([t])
        if t.imported_object_paths:
            out[cat] = unreal.load_asset(t.imported_object_paths[0])
    return out


def instance_for(cat, c, parents, textures):
    path = MAT + '/MI_' + cat
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    tex = textures.get(cat)
    parent = parents['unlit'] if c.get('unlit') else parents['tex'] if tex else parents['vc']
    mi = at.create_asset('MI_' + cat, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    col = c.get('color', [1, 1, 1])
    mel.set_material_instance_vector_parameter_value(mi, 'Tint', unreal.LinearColor(col[0], col[1], col[2], 1))
    if not c.get('unlit'):
        mel.set_material_instance_scalar_parameter_value(mi, 'Roughness', float(c.get('roughness', 0.8)))
        mel.set_material_instance_scalar_parameter_value(mi, 'Metallic', float(c.get('metalness', 0)))
        e = c.get('emissive', [0, 0, 0])
        mel.set_material_instance_vector_parameter_value(mi, 'Emissive', unreal.LinearColor(e[0], e[1], e[2], 1))
    if tex:
        mel.set_material_instance_texture_parameter_value(mi, 'Tex', tex)
    eal.save_loaded_asset(mi)
    return mi


# ------------------------------------------------------------------ meshes
def pipeline():
    p = unreal.InterchangeGenericAssetsPipeline()
    cm = p.get_editor_property('common_meshes_properties')
    cm.set_editor_property('use_full_precision_u_vs', True)
    cm.set_editor_property('recompute_normals', False)
    mp = p.get_editor_property('mesh_pipeline')
    mp.set_editor_property('build_nanite', True)
    mp.set_editor_property('generate_lightmap_u_vs', False)
    mp.set_editor_property('collision', False)
    mat = p.get_editor_property('material_pipeline')
    mat.set_editor_property('import_materials', False)
    return p


MAT_CACHE = {}


def main():
    manifest = json.load(open(os.path.join(SRC, 'manifest.json')))
    resume = eal.does_asset_exist(MAT + '/M_Facade')
    if resume:   # an earlier run made the materials: keep them (the imported meshes already point at them)
        load = lambda n: unreal.load_asset(MAT + '/' + n)
        parents = {'vc': load('M_CityVC'), 'tex': load('M_CityTex'), 'unlit': load('M_CityUnlit')}
        facade = load('M_Facade')
        for cat in manifest['categories']:
            if eal.does_asset_exist(MAT + '/MI_' + cat):
                MAT_CACHE[cat] = load('MI_' + cat)
        textures = {}
        for cat, c in manifest['categories'].items():
            if c.get('texture') and not MAT_CACHE.get(cat):
                textures = import_textures(manifest)
                break
    else:
        parents = {'vc': city_material('M_CityVC', False, False), 'tex': city_material('M_CityTex', True, False),
                   'unlit': city_material('M_CityUnlit', False, True)}
        facade = facade_material()
        textures = import_textures(manifest)
    log('materials ready')
    pipe = pipeline()
    total = 0
    for cat, c in manifest['categories'].items():
        folder = os.path.join(SRC, cat)
        if not os.path.isdir(folder):
            continue
        mat = facade if c.get('facade') else MAT_CACHE.get(cat) or instance_for(cat, c, parents, textures)
        n = 0
        # one tile per import (a whole category at once runs out of memory on the 50 MB detail tiles); tiles already
        # imported by an earlier run are skipped
        for f in sorted(os.listdir(folder)):
            if not f.endswith('.glb'):
                continue
            name = f[:-4]
            if eal.does_asset_exist('%s/%s/%s' % (DST, cat, name)):
                continue
            t = unreal.AssetImportTask()
            t.filename = os.path.join(folder, f)
            t.destination_path = '%s/%s' % (DST, cat)
            t.automated = True
            t.save = False
            t.replace_existing = True
            t.set_editor_property('options', pipe)
            at.import_asset_tasks([t])
            for p in t.imported_object_paths:
                mesh = unreal.load_asset(p)
                if not isinstance(mesh, unreal.StaticMesh):
                    continue
                mesh.set_material(0, mat)
                bs = mesh.get_editor_property('body_setup')
                if bs:
                    bs.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                eal.save_loaded_asset(mesh)
                n += 1
            unreal.SystemLibrary.collect_garbage()
        total += n
        log('%s: %d meshes' % (cat, n))
    log('done: %d meshes' % total)


main()
