# Full browser-city shaders in Unreal: the facade (windows, interiors, storefronts, curtain walls, wall texture arrays)
# and the street shaders (asphalt, sidewalks + curbs, worn lane markings), ported from spiderbench/src/world/facade.js
# and ground.js by Tools/glsl2hlsl.py into Tools/shaders/*.hlsl and run inside one Custom node per material.
#   python -I Tools/glsl2hlsl.py; python -I Tools/prep_city_textures.py
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/city_materials.py
# M_Facade is rebuilt in place (every building mesh already points at it); the street tiles are re-imported from
# Import/city (exported with their aRoad / aRect attributes in TEXCOORD_1.. , see manifest customAttrs).
import json
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'Import', 'city')
TEX_SRC = os.path.join(HERE, '..', 'Import', 'tex_ue')
DST = '/Game/City'
MAT = DST + '/Materials'
TEX = DST + '/Tex'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
DEBUG = int(os.environ.get('SB_DEBUG', '0'))   # 1: facade shows internal stages per screen quadrant


def log(m):
    unreal.log_warning('SB_MAT ' + m)


def hlsl(name):
    return open(os.path.join(HERE, 'shaders', name + '.hlsl')).read()


# ------------------------------------------------------------------ textures
SRGB = {'asphalt_col', 'sidewalk_col', 'curb_col', 'interiors', 'signs', 'markings'}
CLAMP = {'interiors', 'signs', 'markings', 'asphalt_decals'}


def import_tex(stem):
    path = '%s/%s' % (TEX, stem)
    t = unreal.AssetImportTask()
    t.filename = os.path.join(TEX_SRC, stem + '.png')
    t.destination_path = TEX
    t.automated = True
    t.save = False
    t.replace_existing = True
    at.import_asset_tasks([t])
    tx = unreal.load_asset(path)
    srgb = stem in SRGB or stem.startswith('wallC')
    tx.set_editor_property('srgb', srgb)
    if not srgb:
        tx.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
    if stem in CLAMP:
        tx.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
        tx.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    eal.save_loaded_asset(tx)
    return tx


def tex_array(name, layers, srgb):
    path = '%s/%s' % (TEX, name)
    if eal.does_asset_exist(path):   # update in place (M_Facade references it)
        arr = unreal.load_asset(path)
    else:
        arr = at.create_asset(name, TEX, unreal.Texture2DArray, unreal.Texture2DArrayFactory())
    if arr is None:
        raise RuntimeError('could not create ' + name)
    try:
        if len(arr.get_editor_property('source_textures')) != len(layers):
            arr.set_editor_property('source_textures', layers)
    except Exception as e:
        log('source_textures: %s' % e)
    arr.set_editor_property('srgb', srgb)
    if not srgb:
        arr.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(arr)
    log('%s: %d layers' % (name, len(layers)))
    return arr


# ------------------------------------------------------------------ material graph helpers
def material(name):
    """existing material emptied in place (keeps every reference to it), else a new one"""
    path = MAT + '/' + name
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = at.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('tangent_space_normal', False)
    m.set_editor_property('used_with_nanite', True)   # (else the Nanite city meshes fall back to the default material)
    return m


def expr(m, cls, x, y):
    return mel.create_material_expression(m, cls, x, y)


def uv(m, i, y):
    t = expr(m, unreal.MaterialExpressionTextureCoordinate, -1400, y)
    t.set_editor_property('coordinate_index', i)
    return t


def append(m, a, b, y):
    e = expr(m, unreal.MaterialExpressionAppendVector, -1200, y)
    mel.connect_material_expressions(a, '', e, 'A')
    mel.connect_material_expressions(b, '', e, 'B')
    return e


def texobj(m, tex, y):
    e = expr(m, unreal.MaterialExpressionTextureObject, -1400, y)
    e.set_editor_property('texture', tex)
    return e


def custom(m, code, inputs, outputs, out_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
    """inputs: [(name, expression)], outputs: [(name, CMOT)]"""
    c = expr(m, unreal.MaterialExpressionCustom, -600, 0)
    c.set_editor_property('code', code)
    c.set_editor_property('output_type', out_type)
    ins = []
    for n, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n)
        ins.append(ci)
    c.set_editor_property('inputs', ins)
    outs = []
    for n, t in outputs:
        o = unreal.CustomOutput()
        o.set_editor_property('output_name', n)
        o.set_editor_property('output_type', t)
        outs.append(o)
    c.set_editor_property('additional_outputs', outs)
    for n, src in inputs:
        mel.connect_material_expressions(src, '', c, n)
    return c


F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3


def common_inputs(m):
    return [('WP', expr(m, unreal.MaterialExpressionWorldPosition, -1400, 900)),
            ('CP', expr(m, unreal.MaterialExpressionCameraPositionWS, -1400, 960)),
            ('N', expr(m, unreal.MaterialExpressionVertexNormalWS, -1400, 1020))]


# three.js world (metres, Y up) <-> Unreal world (cm, Z up): three (x, y, z) = UE (x, z, y) / 100
TO_THREE = '''
float3 t_wp = float3(WP.x, WP.z, WP.y) / 100.0;
float3 t_cp = float3(CP.x, CP.z, CP.y) / 100.0;
float3 t_n = normalize(float3(N.x, N.z, N.y));
'''

FACADE_MAIN = TO_THREE + '''
SB_facade G;
G.initG();
G.vFac = UV0; G.vF = F; G.vS = S; G.vW = W; G.vTint = Tint;
float xp = floor(X.y + 0.5), xd = floor(xp / 100.0 + 1e-3), xr = xp - 100.0 * xd, xg = floor(xr / 10.0 + 1e-3);
G.vX = float4(X.x, xr - 10.0 * xg, xg, xd / 100.0);      // (resid, lintel, glass, depth) unpacked from TEXCOORD_7
G.vWPos = t_wp; G.cameraPosition = t_cp; G.vWN = t_n;
G.uInteriorGain = 0.5; G.uShopGain = 0.7; G.uNightK = NightK; G.uDnTime = Time;
Surf FS = G.facade(TEXA);
float3 Nw = t_n;
float3 Tw = Nw.y > 0.5 ? float3(1.0, 0.0, 0.0) : (Nw.y < -0.5 ? float3(1.0, 0.0, 0.0) : normalize(cross(float3(0.0, 1.0, 0.0), Nw)));
float3 Bw = Nw.y > 0.5 ? float3(0.0, 0.0, -1.0) : (Nw.y < -0.5 ? float3(0.0, 0.0, 1.0) : float3(0.0, 1.0, 0.0));
float3 nw = normalize(Tw * FS.n.x + Bw * FS.n.y + Nw * FS.n.z);
WN = float3(nw.x, nw.z, nw.y);
Rough = FS.rough; Metal = FS.metal; Emis = FS.emis;
Spec = lerp(0.5, G.gF0 / 0.08, saturate(G.gGlass));
#if SB_DEBUG
{   // quadrants: albedo | raw wall layer 2 | floor/bay grid | style, layer, metal
  float3 dbg;
  if (SP.x < 0.5 && SP.y < 0.5) dbg = FS.alb;
  else if (SP.y < 0.5) dbg = tWallC.SampleLevel(tWallCSampler, float3(UV0 / 3.0, 2.0), 0.0).rgb;
  else if (SP.x < 0.5) dbg = float3(frac(UV0.x / max(F.y, 0.5)), frac((UV0.y - W.z) / max(F.x, 0.5)), 0.0);
  else dbg = float3(S.w / 4.0, frac(S.x / 16.0), FS.metal);
  Emis = dbg; Rough = 1.0; Metal = 0.0; Spec = 0.0;
  return float3(0, 0, 0);
}
#endif
return FS.alb;
'''

ASPHALT_MAIN = TO_THREE + '''
SB_asphalt G;
G.initG();
G.vWP = t_wp; G.cameraPosition = t_cp; G.vRoad = float3(R1.x, R1.y, R2.x);
float3 c = G.asphalt(TEXA);
Rough = G.aR;
WN = normalize(G.aN);          // three (aN.x, aN.z, aN.y) -> Unreal axes = aN as is
return c;
'''

SIDEWALK_MAIN = TO_THREE + '''
SB_sidewalk G;
G.initG();
G.vWP = t_wp; G.cameraPosition = t_cp; G.vWN = t_n; G.vRect = float4(R1.x, R1.y, R2.x, R2.y);
float3 c = G.walk(TEXA);
Rough = G.sR;
WN = t_n.y > 0.5 ? normalize(G.sN) : N;
return c;
'''

MARKINGS_MAIN = '''
float2 p = WP.xy / 100.0;                  // three world xz
float3 w1 = tNoise.Sample(tNoiseSampler, p / 2.3).rgb, w2 = tNoise.Sample(tNoiseSampler, p / 0.37).rgb;
float wear = smoothstep(0.35, 0.8, w1.g * 0.7 + w2.r * 0.5);
float a = A * (1.0 - 0.45 * wear);
float chip = smoothstep(0.58, 0.72, tNoise.Sample(tNoiseSampler, p / 0.11 + 0.37).g);
a *= 1.0 - 0.6 * chip * (0.4 + 0.6 * wear);
float3 c = C * (0.86 + 0.1 * w2.b) * float3(1.0, 0.985, 0.95);
float skZ = tNoise.Sample(tNoiseSampler, float2(p.x / 0.5, p.y / 14.0) + 0.21).g;
float skX = tNoise.Sample(tNoiseSampler, float2(p.x / 14.0, p.y / 0.5) + 0.63).b;
c *= 1.0 - 0.3 * smoothstep(0.45, 0.8, max(skZ, skX));
a *= 1.0 - 0.5 * smoothstep(0.55, 0.75, tNoise.Sample(tNoiseSampler, p / 5.3 + 0.11).r);
Alpha = a;
return c;
'''


def finish(m, c, props):
    for out, prop in props:
        mel.connect_material_property(c, out, prop)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    log('%s compiled' % m.get_name())
    return m


def night_collection():
    """MPC_City: NightK (0 day .. 1 night), driven every frame by AGreyboxCity's time of day."""
    path = DST + '/MPC_City'
    mpc = unreal.load_asset(path)
    if mpc is None:
        mpc = at.create_asset('MPC_City', DST, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    p = unreal.CollectionScalarParameter()
    p.set_editor_property('parameter_name', 'NightK')
    p.set_editor_property('default_value', 0.0)
    mpc.set_editor_property('scalar_parameters', [p])
    eal.save_loaded_asset(mpc)
    return mpc


def night_input(m, y):
    e = expr(m, unreal.MaterialExpressionCollectionParameter, -1400, y)
    e.set_editor_property('collection', night_collection())
    e.set_editor_property('parameter_name', 'NightK')
    return e


def facade_material(T):
    m = material('M_Facade')
    vc = expr(m, unreal.MaterialExpressionVertexColor, -1400, 700)
    tint = expr(m, unreal.MaterialExpressionMultiply, -1200, 700)
    mel.connect_material_expressions(vc, '', tint, 'A')
    tint.set_editor_property('const_b', 2.0)
    time = expr(m, unreal.MaterialExpressionTime, -1400, 800)
    ins = [('UV0', uv(m, 0, 0)), ('F', append(m, uv(m, 1, 60), uv(m, 2, 120), 90)),
           ('S', append(m, uv(m, 3, 180), uv(m, 4, 240), 210)), ('W', append(m, uv(m, 5, 300), uv(m, 6, 360), 330)),
           ('X', uv(m, 7, 420)), ('Tint', tint), ('Time', time), ('NightK', night_input(m, 860))] + common_inputs(m)
    if DEBUG:
        ins.append(('SP', expr(m, unreal.MaterialExpressionScreenPosition, -1400, 1500)))
    for i, k in enumerate(['tWallC', 'tWallN', 'tWallH', 'tDetail', 'tInterior', 'tSigns', 'tNoise']):
        ins.append((k, texobj(m, T[k], 1100 + 60 * i)))
    c = custom(m, '#define SB_DEBUG %d' % DEBUG + chr(10) + hlsl('facade') + FACADE_MAIN, ins,
               [('Rough', F1), ('Metal', F1), ('Spec', F1), ('Emis', F3), ('WN', F3)])
    return finish(m, c, [('', MP.MP_BASE_COLOR), ('Rough', MP.MP_ROUGHNESS), ('Metal', MP.MP_METALLIC),
                         ('Spec', MP.MP_SPECULAR), ('Emis', MP.MP_EMISSIVE_COLOR), ('WN', MP.MP_NORMAL)])


def street_material(name, code, T, texnames):
    m = material(name)
    ins = [('R1', uv(m, 1, 60)), ('R2', uv(m, 2, 120))] + common_inputs(m)
    for i, (k, tx) in enumerate(texnames):
        ins.append((k, texobj(m, T[tx], 1100 + 60 * i)))
    c = custom(m, code, ins, [('Rough', F1), ('WN', F3)])
    return finish(m, c, [('', MP.MP_BASE_COLOR), ('Rough', MP.MP_ROUGHNESS), ('WN', MP.MP_NORMAL)])


def markings_material(T):
    m = material('M_Markings')
    m.set_editor_property('tangent_space_normal', True)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    tex = expr(m, unreal.MaterialExpressionTextureSample, -1400, 0)
    tex.set_editor_property('texture', T['markings'])
    vc = expr(m, unreal.MaterialExpressionVertexColor, -1400, 300)
    col = expr(m, unreal.MaterialExpressionMultiply, -1200, 100)
    mel.connect_material_expressions(tex, 'RGB', col, 'A')
    mel.connect_material_expressions(vc, '', col, 'B')
    al = expr(m, unreal.MaterialExpressionMultiply, -1200, 250)
    mel.connect_material_expressions(tex, 'A', al, 'A')
    mel.connect_material_expressions(vc, 'A', al, 'B')
    c = custom(m, MARKINGS_MAIN, [('C', col), ('A', al), ('WP', expr(m, unreal.MaterialExpressionWorldPosition, -1400, 500)),
                                  ('tNoise', texobj(m, T['noise'], 600))], [('Alpha', F1)])
    mel.connect_material_property(c, 'Alpha', MP.MP_OPACITY_MASK)
    mel.connect_material_property(expr_const(m, 0.7), '', MP.MP_ROUGHNESS)
    lift = expr(m, unreal.MaterialExpressionConstant3Vector, -300, 500)   # (browser: polygonOffset) 1.5 cm above the road
    lift.set_editor_property('constant', unreal.LinearColor(0, 0, 1.5, 1))
    mel.connect_material_property(lift, '', MP.MP_WORLD_POSITION_OFFSET)
    return finish(m, c, [('', MP.MP_BASE_COLOR)])


def expr_const(m, v):
    e = expr(m, unreal.MaterialExpressionConstant, -300, 400)
    e.set_editor_property('r', v)
    return e


# ------------------------------------------------------------------ street meshes
def pipeline():
    p = unreal.InterchangeGenericAssetsPipeline()
    cm = p.get_editor_property('common_meshes_properties')
    cm.set_editor_property('use_full_precision_u_vs', True)
    cm.set_editor_property('recompute_normals', False)
    mp = p.get_editor_property('mesh_pipeline')
    mp.set_editor_property('build_nanite', True)
    mp.set_editor_property('generate_lightmap_u_vs', False)
    mp.set_editor_property('collision', False)
    p.get_editor_property('material_pipeline').set_editor_property('import_materials', False)
    return p


def reimport(cat, mat):
    folder = os.path.join(SRC, cat)
    for f in sorted(os.listdir(folder)):
        if not f.endswith('.glb'):
            continue
        t = unreal.AssetImportTask()
        t.filename = os.path.join(folder, f)
        t.destination_path = '%s/%s' % (DST, cat)
        t.automated = True
        t.save = False
        t.replace_existing = True
        t.set_editor_property('options', pipeline())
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
            log('%s -> %s' % (p, mat.get_name()))
        unreal.SystemLibrary.collect_garbage()


def facade_meshes_off_nanite():
    """Nanite meshes keep only 4 UV channels and the facade data needs 8 (export_city.js FACADE_PACK): the facade
    categories render as regular static meshes (plain boxes, cheap) so every packed parameter reaches M_Facade"""
    manifest = json.load(open(os.path.join(SRC, 'manifest.json')))
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    n = 0
    for cat, c in manifest['categories'].items():
        if not c.get('facade'):
            continue
        for a in reg.get_assets_by_path('%s/%s' % (DST, cat), recursive=True):
            if a.asset_class_path.asset_name != 'StaticMesh':
                continue
            mesh = a.get_asset()
            ns = mesh.get_editor_property('nanite_settings')
            if ns.get_editor_property('enabled'):
                ns.set_editor_property('enabled', False)
                mesh.set_editor_property('nanite_settings', ns)
                eal.save_loaded_asset(mesh)
                n += 1
        unreal.SystemLibrary.collect_garbage()
    log('facade meshes switched off Nanite: %d' % n)


def main():
    unreal.SystemLibrary.execute_console_command(None, 'r.AllowTexture2DArrayCreation 1')
    mats_only = os.environ.get('SB_MATS_ONLY') == '1'
    flat = ['asphalt_col', 'asphalt_nrm', 'asphalt_macro', 'asphalt_decals', 'sidewalk_col', 'sidewalk_nrm', 'curb_col',
            'interiors', 'signs', 'markings', 'noise', 'detail_nrm']
    T = {s: (unreal.load_asset('%s/%s' % (TEX, s)) if mats_only else import_tex(s)) for s in flat}
    if mats_only:
        T['tWallC'] = unreal.load_asset('%s/TA_WallC' % TEX)
        T['tWallN'] = unreal.load_asset('%s/TA_WallN' % TEX)
        T['tWallH'] = unreal.load_asset('%s/TA_WallH' % TEX)
    else:
        layers = {}
        for key, stem, n in (('tWallC', 'wallC', 16), ('tWallN', 'wallN', 16), ('tWallH', 'wallH', 17)):
            layers[key] = [import_tex('%s_%02d' % (stem, i)) for i in range(n)]
        log('textures imported')
        T['tWallC'] = tex_array('TA_WallC', layers['tWallC'], True)
        T['tWallN'] = tex_array('TA_WallN', layers['tWallN'], False)
        T['tWallH'] = tex_array('TA_WallH', layers['tWallH'], False)
    T.update(tDetail=T['detail_nrm'], tInterior=T['interiors'], tSigns=T['signs'], tNoise=T['noise'])

    if not mats_only:
        facade_meshes_off_nanite()
    facade_material(T)
    asphalt = street_material('M_Asphalt', hlsl('asphalt') + ASPHALT_MAIN, T,
                              [('tCol', 'asphalt_col'), ('tNrm', 'asphalt_nrm'), ('tMacro', 'asphalt_macro'),
                               ('tNoise', 'noise'), ('tDec', 'asphalt_decals')])
    sidewalk = street_material('M_Sidewalk', hlsl('sidewalk') + SIDEWALK_MAIN, T,
                               [('tCol', 'sidewalk_col'), ('tNrm', 'sidewalk_nrm'), ('tNoise', 'noise'), ('tCurb', 'curb_col')])
    markings = markings_material(T)
    if not mats_only:
        for cat, mat in (('asphalt', asphalt), ('sidewalks', sidewalk), ('markings', markings)):
            reimport(cat, mat)
    log('done')


main()
