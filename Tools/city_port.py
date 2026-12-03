# Ported browser materials for every non-facade city category (Tools/city_shaders.py output in Tools/shaders/city):
# imports the captured textures (Import/city/shaders/u_*.png, texture arrays from their _NN layers), builds
# /Game/City/Materials/M_<cat> (one Custom node: base colour, roughness, metalness, emissive, opacity, world normal),
# re-imports the categories exported with per-vertex shader data (REEXPORTED) and assigns the materials.
# Categories needing more than UV0..3 render as regular meshes (Nanite keeps only 4 UV channels).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/city_port.py
import json
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SHD = os.path.join(HERE, 'shaders', 'city')
CAP = os.path.join(HERE, '..', 'Import', 'city', 'shaders')
SRC = os.path.join(HERE, '..', 'Import', 'city')
DST = '/Game/City'
MAT = DST + '/Materials'
TEX = DST + '/Tex/Ported'
REEXPORTED = ['coast', 'detail', 'grandCentral', 'highways', 'metlifeFins', 'parkPodium', 'park-setpieces',
              'park-skylights', 'roofs', 'seawall+parkwall', 'signage', 'tsShops']
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
TEXCACHE = {}


def log(m):
    unreal.log_warning('SB_PORT ' + m)


def import_png(path, name):
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = TEX
    t.destination_name = name
    t.automated = True
    t.save = False
    t.replace_existing = True
    at.import_asset_tasks([t])
    return unreal.load_asset('%s/%s' % (TEX, name))


def setup(tx, info):
    tx.set_editor_property('srgb', bool(info['srgb']))
    if not info['srgb']:
        tx.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
    if not info['repeat']:
        tx.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
        tx.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    eal.save_loaded_asset(tx)


def texture(info):
    if not info or not info.get('tex'):
        return None
    key = info['tex']
    if key in TEXCACHE:
        return TEXCACHE[key]
    if info['array']:
        layers = []
        for i in range(info['layers']):
            f = os.path.join(CAP, '%s_%02d.png' % (key, i))
            if not os.path.exists(f):
                break
            lt = import_png(f, '%s_%02d' % (key, i))
            setup(lt, info)
            layers.append(lt)
        if not layers:
            return None
        path = '%s/TA_%s' % (TEX, key)
        arr = unreal.load_asset(path) if eal.does_asset_exist(path) else \
            at.create_asset('TA_' + key, TEX, unreal.Texture2DArray, unreal.Texture2DArrayFactory())
        arr.set_editor_property('source_textures', layers)
        setup(arr, info)
        tx = arr
    else:
        f = os.path.join(CAP, key + '.png')
        if not os.path.exists(f):
            return None
        tx = import_png(f, key)
        setup(tx, info)
    TEXCACHE[key] = tx
    return tx


DEFAULT2D = None


def material(name):
    path = MAT + '/' + name
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = at.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('tangent_space_normal', False)
    m.set_editor_property('used_with_nanite', True)
    return m


def expr(m, cls, x, y):
    return mel.create_material_expression(m, cls, x, y)


def vertex_rgba(m, node):
    """vertex colour as float4 (the node's default output is RGB only)"""
    vc = node(unreal.MaterialExpressionVertexColor)
    ap = node(unreal.MaterialExpressionAppendVector)
    mel.connect_material_expressions(vc, '', ap, 'A')
    mel.connect_material_expressions(vc, 'A', ap, 'B')
    return ap


def build(cat, meta):
    base = meta['base']
    m = material('M_' + cat)
    unlit = base['type'] == 'MeshBasicMaterial'
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT if unlit else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    masked = base.get('transparent') or base.get('alphaTest', 0) > 0
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED if masked else unreal.BlendMode.BLEND_OPAQUE)
    if masked:
        m.set_editor_property('opacity_mask_clip_value', max(0.05, float(base.get('alphaTest') or 0.33)))
    y = [0]

    def node(cls, **props):
        e = expr(m, cls, -1400, y[0])
        y[0] += 70
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e
    ins = [('UV0', node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=0)),
           ('VC', vertex_rgba(m, node)),
           ('WP', node(unreal.MaterialExpressionWorldPosition)),
           ('CP', node(unreal.MaterialExpressionCameraPositionWS)),
           ('N', node(unreal.MaterialExpressionVertexNormalWS)),
           ('Time', node(unreal.MaterialExpressionTime))]
    for i in range(1, meta['channels'] + 1):
        ins.append(('U%d' % i, node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=i)))
    for k, info in meta['textures'].items():
        tx = texture(info) or (TEXCACHE.get('_black') if not info.get('array') else None)
        if tx is None and info.get('array'):
            log('%s: no texture for array %s' % (cat, k))
            return None
        ins.append((k, node(unreal.MaterialExpressionTextureObject, texture=tx)))
    c = expr(m, unreal.MaterialExpressionCustom, -600, 0)
    c.set_editor_property('code', open(os.path.join(SHD, cat + '.hlsl')).read())
    c.set_editor_property('output_type', F3)
    cis = []
    for n, _ in ins:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n)
        cis.append(ci)
    c.set_editor_property('inputs', cis)
    outs = []
    for n, t in (('Rough', F1), ('Metal', F1), ('Emis', F3), ('Alpha', F1), ('WN', F3)):
        o = unreal.CustomOutput()
        o.set_editor_property('output_name', n)
        o.set_editor_property('output_type', t)
        outs.append(o)
    c.set_editor_property('additional_outputs', outs)
    for n, src in ins:
        mel.connect_material_expressions(src, '', c, n)
    if unlit:
        add = expr(m, unreal.MaterialExpressionAdd, -300, 0)
        mel.connect_material_expressions(c, '', add, 'A')
        mel.connect_material_expressions(c, 'Emis', add, 'B')
        mel.connect_material_property(add, '', MP.MP_EMISSIVE_COLOR)
    else:
        mel.connect_material_property(c, '', MP.MP_BASE_COLOR)
        mel.connect_material_property(c, 'Rough', MP.MP_ROUGHNESS)
        mel.connect_material_property(c, 'Metal', MP.MP_METALLIC)
        mel.connect_material_property(c, 'Emis', MP.MP_EMISSIVE_COLOR)
        mel.connect_material_property(c, 'WN', MP.MP_NORMAL)
    if masked:
        mel.connect_material_property(c, 'Alpha', MP.MP_OPACITY_MASK)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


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


def finish_mesh(mesh, mat, nanite):
    mesh.set_material(0, mat)
    bs = mesh.get_editor_property('body_setup')
    if bs:
        bs.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    ns = mesh.get_editor_property('nanite_settings')
    if ns.get_editor_property('enabled') != nanite:
        ns.set_editor_property('enabled', nanite)
        mesh.set_editor_property('nanite_settings', ns)
    eal.save_loaded_asset(mesh)


def main():
    global TEXCACHE
    black = '/Engine/EngineResources/Black'
    TEXCACHE['_black'] = unreal.load_asset(black)
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    cats = sorted(f[:-5] for f in os.listdir(SHD) if f.endswith('.json'))
    done = 0
    start = os.environ.get('SB_START', '')   # resume after a crash: first category to (re)build
    BESPOKE = {'facade', 'facadeLod', 'hero', 'asphalt', 'sidewalks', 'markings', 'steam'}
    for cat in cats:
        if cat in BESPOKE or cat < start:
            continue
        meta = json.load(open(os.path.join(SHD, cat + '.json')))
        if not meta.get('ok') or not eal.does_directory_exist('%s/%s' % (DST, cat)):
            continue
        mat = build(cat, meta)
        if not mat:
            continue
        if os.environ.get('SB_MATS_ONLY') == '1':
            done += 1
            log('%s: material rebuilt' % cat)
            continue
        nanite = meta['channels'] <= 3
        if cat in REEXPORTED and os.path.isdir(os.path.join(SRC, cat)):
            for f in sorted(os.listdir(os.path.join(SRC, cat))):
                if not f.endswith('.glb'):
                    continue
                t = unreal.AssetImportTask()
                t.filename = os.path.join(SRC, cat, f)
                t.destination_path = '%s/%s' % (DST, cat)
                t.automated = True
                t.save = False
                t.replace_existing = True
                t.set_editor_property('options', pipeline())
                at.import_asset_tasks([t])
                if t.imported_object_paths:   # (disk is tight: the export is not needed once imported)
                    os.remove(t.filename)
                unreal.SystemLibrary.collect_garbage()
        n = 0
        for a in reg.get_assets_by_path('%s/%s' % (DST, cat), recursive=True):
            if a.asset_class_path.asset_name == 'StaticMesh':
                finish_mesh(a.get_asset(), mat, nanite)
                n += 1
        unreal.SystemLibrary.collect_garbage()
        done += 1
        log('%s: %d meshes, %s%s' % (cat, n, 'nanite' if nanite else 'regular', ' (re-imported)' if cat in REEXPORTED else ''))
    log('done: %d categories' % done)


main()
