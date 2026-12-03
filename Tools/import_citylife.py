# City life assets: the browser game's traffic models (Import/citylife/vehicles.glb, uv0 = colour atlas, uv1.x = part id,
# COLOR_0.r = baked AO) -> /Game/CityLife/Vehicles + M_Vehicle (per-instance paint tint = custom data 0..2), and the
# Microsoft Rocketbox pedestrians (Import/rocketbox: avatars/*.glb sharing one Bip01 skeleton, anims/*.fbx in place)
# -> /Game/CityLife/People. Rocketbox: MIT, Copyright (c) 2020 Microsoft (Import/rocketbox/LICENSES.md).
#   UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=Tools/import_citylife.py
import os
import unreal

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Import')
VEH = '/Game/CityLife/Vehicles'
PPL = '/Game/CityLife/People'
PROPS = '/Game/CityLife/Props'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()


def log(m):
    unreal.log_warning('SB_LIFE ' + m)


def setp(obj, name, val):
    try:
        obj.set_editor_property(name, val)
        return True
    except Exception as e:
        log('  (no property %s on %s: %s)' % (name, type(obj).__name__, e))
        return False


def run(filename, dest, pipe):
    t = unreal.AssetImportTask()
    t.filename = filename
    t.destination_path = dest
    t.automated = True
    t.save = False
    t.replace_existing = True
    if pipe is not None:
        t.set_editor_property('options', pipe)
    at.import_asset_tasks([t])
    return [unreal.load_asset(p) for p in t.imported_object_paths]


# ------------------------------------------------------------------ vehicles
def vehicles():
    if [a for a in reg.get_assets_by_path(VEH, recursive=True) if a.asset_class_path.asset_name == 'StaticMesh']:
        log('vehicles already imported')
        return
    p = unreal.InterchangeGenericAssetsPipeline()
    cm = p.get_editor_property('common_meshes_properties')
    setp(cm, 'use_full_precision_u_vs', True)
    setp(cm, 'recompute_normals', False)
    setp(cm, 'vertex_color_import_option', unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE)
    mp = p.get_editor_property('mesh_pipeline')
    setp(mp, 'build_nanite', False)
    setp(mp, 'generate_lightmap_u_vs', False)
    setp(mp, 'collision', False)
    setp(mp, 'combine_static_meshes', False)
    setp(p.get_editor_property('material_pipeline'), 'import_materials', False)
    objs = run(os.path.join(ROOT, 'citylife', 'vehicles.glb'), VEH, p)
    for o in objs:
        if isinstance(o, unreal.StaticMesh) and (o.get_name().endswith('_l1') or o.get_name().endswith('_l2')):
            eal.delete_asset(o.get_path_name())
    tex = unreal.load_asset(VEH + '/T_VehicleAtlas') or run(os.path.join(ROOT, 'citylife', 'T_VehicleAtlas.png'), VEH, None)[0]
    mat = vehicle_material(tex)
    n = 0
    for a in reg.get_assets_by_path(VEH, recursive=True):
        if a.asset_class_path.asset_name == 'StaticMesh':
            m = a.get_asset()
            m.set_material(0, mat)
            eal.save_loaded_asset(m)
            n += 1
    eal.save_directory(VEH)
    log('vehicles: %d meshes' % n)


def custom(mat, code, out_type, inputs, x, y):
    c = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property('code', code)
    c.set_editor_property('output_type', out_type)
    ins = []
    for name in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', name)
        ins.append(ci)
    c.set_editor_property('inputs', ins)
    return c


def vehicle_material(tex):
    path = VEH + '/M_Vehicle'
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = at.create_asset('M_Vehicle', VEH, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    # camera fade: a car the camera is inside / against dithers out (custom data 7 = fade 0..1), like the PS5 games
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -900, 0)
    ts.texture = tex
    uv1 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 300)
    uv1.set_editor_property('coordinate_index', 1)
    part = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -700, 300)
    part.set_editor_property('r', True)
    part.set_editor_property('g', False)
    mel.connect_material_expressions(uv1, '', part, '')
    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -900, 450)
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData3Vector, -900, 600)
    tint.set_editor_property('data_index', 0)
    C3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    base = custom(mat, 'int P = (int)(Part + 0.5); float3 c = Col;\n'
                       'if (P == 1) c *= Tint; else if (P == 3) c = float3(0.012, 0.014, 0.016);\n'
                       'return c * pow(saturate(AO), 0.4545);', C3, ['Col', 'Part', 'Tint', 'AO'], -400, 0)
    rm = custom(mat, 'int P = (int)(Part + 0.5); float r = 0.7, m = 0;\n'
                     'if (P == 1) r = 0.32; else if (P == 2) { r = 0.28; m = 1; } else if (P == 3) r = 0.04;\n'
                     'else if (P == 4 || P == 8) r = 0.2; else if (P == 5) r = 0.92; else if (P == 6) r = 0.55;\n'
                     'else if (P == 7) { r = 0.08; m = 0.6; } else if (P == 9) r = 0.85; else if (P == 15) r = 0.3;\n'
                     'return float3(r, m, 0);', C3, ['Part'], -400, 300)
    em = custom(mat, 'int P = (int)(Part + 0.5);\n'
                     'if (P == 4) return Col * 0.4 + float3(1.0, 0.78, 0.5) * 9.0 * NK;\n'
                     'if (P == 7) return float3(0.12, 0.12, 0.12) + float3(1.0, 0.93, 0.8) * 7.0 * NK;\n'
                     'if (P == 8) return Col * (0.3 + 2.2 * NK); if (P == 15) return Col * 0.25 * (1.0 + 1.5 * NK); return float3(0, 0, 0);',
                C3, ['Col', 'Part', 'NK'], -400, 550)
    nk = mel.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -900, 700)   # night (MPC_City)
    nk.set_editor_property('collection', unreal.load_asset('/Game/City/MPC_City'))
    nk.set_editor_property('parameter_name', 'NightK')
    mel.connect_material_expressions(nk, '', em, 'NK')
    mel.connect_material_expressions(ts, 'RGB', base, 'Col')
    mel.connect_material_expressions(part, '', base, 'Part')
    mel.connect_material_expressions(tint, '', base, 'Tint')
    mel.connect_material_expressions(vc, 'R', base, 'AO')
    mel.connect_material_expressions(part, '', rm, 'Part')
    mel.connect_material_expressions(ts, 'RGB', em, 'Col')
    mel.connect_material_expressions(part, '', em, 'Part')
    r = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 300)
    r.set_editor_property('r', True)
    r.set_editor_property('g', False)
    m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 400)
    m.set_editor_property('r', False)
    m.set_editor_property('g', True)
    mel.connect_material_expressions(rm, '', r, '')
    mel.connect_material_expressions(rm, '', m, '')
    mel.connect_material_property(base, '', unreal.MaterialProperty.MP_BASE_COLOR)
    fade = mel.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData, -900, 1150)
    fade.set_editor_property('data_index', 7)
    keep = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -700, 1150)
    mel.connect_material_expressions(fade, '', keep, '')
    dith = mel.create_material_expression(mat, unreal.MaterialExpressionMaterialFunctionCall, -500, 1150)
    dith.set_editor_property('material_function', unreal.load_asset('/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA'))
    mel.connect_material_expressions(keep, '', dith, '')   # its first input: the alpha threshold
    mel.connect_material_property(dith, '', unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.connect_material_property(r, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(m, '', unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(em, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # spinning wheels: vertices within the wheel radius of an axle (outer sides only) turn about it by the instance's
    # spin angle; custom data 3 = angle (rad), 4 / 5 = front / rear axle x (cm), 6 = wheel radius (cm, = centre height)
    lp = mel.create_material_expression(mat, unreal.MaterialExpressionLocalPosition, -900, 800)
    cd = []
    for k in range(3, 7):
        e = mel.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData, -900, 860 + 50 * k)
        e.set_editor_property('data_index', k)
        cd.append(e)
    spin = custom(mat, 'float3 p = LP; float ax = p.x > 0 ? AxF : AxR; float2 d = float2(p.x - ax, p.z - R);\n'
                       'if (R <= 0 || abs(p.y) < 55 || length(d) > R * 1.02) return float3(0, 0, 0);\n'
                       'float s = sin(-Ang), c = cos(-Ang); float2 r = float2(d.x * c - d.y * s, d.x * s + d.y * c);\n'
                       'return float3(r.x - d.x, 0, r.y - d.y);', C3, ['LP', 'Ang', 'AxF', 'AxR', 'R'], -400, 850)
    mel.connect_material_expressions(lp, '', spin, 'LP')
    for e, n in zip(cd, ['Ang', 'AxF', 'AxR', 'R']):
        mel.connect_material_expressions(e, '', spin, n)
    tw = mel.create_material_expression(mat, unreal.MaterialExpressionTransform, -150, 850)
    tw.set_editor_property('transform_source_type', unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    tw.set_editor_property('transform_type', unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    mel.connect_material_expressions(spin, '', tw, '')
    mel.connect_material_property(tw, '', unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


# ------------------------------------------------------------------ people
def people_pipe():
    p = unreal.InterchangeGenericAssetsPipeline()
    mp = p.get_editor_property('mesh_pipeline')
    setp(mp, 'import_morph_targets', False)
    setp(mp, 'create_physics_asset', False)
    setp(mp, 'import_static_meshes', False)
    setp(p.get_editor_property('animation_pipeline'), 'import_animations', False)
    return p


def strip_morphs(src, dst):
    """Make an engine-tier glb importable as a skeleton that matches Microsoft's FBX clips:
    1. drop the 175 face morph targets: they are bufferView-less (all-zero) accessors, valid glTF, but Interchange
       rejects every primitive that has them and imports an empty mesh (crowds need no faces);
    2. move the root Bip01's 0.01 scale (cm -> m) into the joints: Bip01 scale 1, every descendant joint translation
       / 100, every inverse bind matrix pre-multiplied by S(0.01). Skinning is unchanged (G' = G.S(100),
       IBM' = S(0.01).IBM), but the skeleton is now plain metres, so the FBX clips (cm) animate it at true size
       instead of blowing the 1/100-scale bind pose up 100x."""
    import json
    import struct
    b = bytearray(open(src, 'rb').read())
    jl = struct.unpack_from('<I', b, 12)[0]
    j = json.loads(bytes(b[20:20 + jl]))
    binoff = 20 + jl + 8
    for m in j['meshes']:
        m.pop('weights', None)
        (m.get('extras') or {}).pop('targetNames', None)
        for pr in m['primitives']:
            pr.pop('targets', None)
    nodes = j['nodes']
    root = next(n for n in nodes if n.get('name') == 'Bip01')
    sc = (root.get('scale') or [1, 1, 1])[0]
    if abs(sc - 1.0) > 1e-6:
        root['scale'] = [1.0, 1.0, 1.0]
        stack = list(root.get('children', []))
        while stack:
            n = nodes[stack.pop()]
            if 'translation' in n:
                n['translation'] = [v * sc for v in n['translation']]
            stack.extend(n.get('children', []))
        for sk in j['skins']:
            acc = j['accessors'][sk['inverseBindMatrices']]
            bv = j['bufferViews'][acc['bufferView']]
            base = binoff + bv.get('byteOffset', 0) + acc.get('byteOffset', 0)
            stride = bv.get('byteStride', 64)
            for i in range(acc['count']):
                o = base + i * stride
                mtx = list(struct.unpack_from('<16f', b, o))
                for c in range(4):
                    for r in range(3):
                        mtx[c * 4 + r] *= sc
                struct.pack_into('<16f', b, o, *mtx)
    js = json.dumps(j, separators=(',', ':')).encode()
    js += b' ' * ((4 - len(js) % 4) % 4)
    rest = bytes(b[20 + jl:])
    out = struct.pack('<III', 0x46546C67, 2, 12 + 8 + len(js) + len(rest)) + struct.pack('<II', len(js), 0x4E4F534A) + js + rest
    open(dst, 'wb').write(out)


def anim_ui(skel):
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', False)
    ui.set_editor_property('import_animations', True)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('skeleton', skel)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property('automated_import_should_detect_type', False)
    return ui


def people():
    """Each avatar gets its own skeleton (some rigs have 80 bones, some 81, so Unreal will not share one) and its own
    copy of the in-place clips under <avatar>/Anims (CityLife.cpp loads them from there)."""
    src = os.path.join(ROOT, 'rocketbox')
    clean = os.path.join(src, 'avatars_ue')
    os.makedirs(clean, exist_ok=True)
    avatars = sorted(f[:-4] for f in os.listdir(os.path.join(src, 'avatars')) if f.endswith('.glb'))
    clips = sorted(f for f in os.listdir(os.path.join(src, 'anims')) if f.endswith('.fbx'))
    for name in avatars:
        dest = '%s/%s' % (PPL, name)
        sms = [a for a in reg.get_assets_by_path(dest, recursive=True) if a.asset_class_path.asset_name == 'SkeletalMesh']
        sm = sms[0].get_asset() if sms else None
        glb = os.path.join(clean, name + '.v2.glb')   # v2: morphs stripped + skeleton in metres (re-import when missing)
        if sm is None or not os.path.exists(glb):
            if eal.does_directory_exist(dest):
                eal.delete_directory(dest)
            strip_morphs(os.path.join(src, 'avatars', name + '.glb'), glb)
            got = [o for o in run(glb, dest, people_pipe()) if isinstance(o, unreal.SkeletalMesh)]
            if not got:
                log('FAILED avatar %s' % name)
                continue
            sm = got[0]
            eal.save_directory(dest)
        skel = sm.get_editor_property('skeleton')
        n = 0
        for f in clips:
            clip = 'A_' + f[:-4]
            if eal.does_asset_exist('%s/Anims/%s' % (dest, clip)):
                continue
            objs = run(os.path.join(src, 'anims', f), dest + '/Anims', anim_ui(skel))
            for o in objs:
                if isinstance(o, unreal.AnimSequence):
                    if o.get_name() != clip:
                        eal.rename_asset(o.get_path_name(), '%s/Anims/%s' % (dest, clip))
                    n += 1
                elif o is not None and eal.does_asset_exist(o.get_path_name()):
                    eal.delete_asset(o.get_path_name())
        eal.save_directory(dest)
        log('avatar %s: bounds %s, %d clips' % (name, sm.get_bounds().box_extent, n))
    if eal.does_directory_exist(PPL + '/Anims'):   # the first run's shared clip folder (one skeleton only)
        eal.delete_directory(PPL + '/Anims')


# ------------------------------------------------------------------ props
def prop_material():
    """M_Prop: the browser's part material for vertex-coloured props (COLOR_0 = colour, uv1.x = part id): roughness /
    metal / glass by part, lamps and lights glow (stronger at night via MPC_City NightK)."""
    path = PROPS + '/M_Prop'
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = at.create_asset('M_Prop', PROPS, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -900, 0)
    uv1 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 300)
    uv1.set_editor_property('coordinate_index', 1)
    part = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -700, 300)
    part.set_editor_property('r', True)
    part.set_editor_property('g', False)
    mel.connect_material_expressions(uv1, '', part, '')
    nk = mel.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -900, 450)
    nk.set_editor_property('collection', unreal.load_asset('/Game/City/MPC_City'))
    nk.set_editor_property('parameter_name', 'NightK')
    C3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    # PAINT (part 1) is white in the model: the browser tints it per instance, by default 0x3b3e40
    base = custom(mat, 'int P = (int)(Part + 0.5); float3 c = Col; if (P == 3) c = float3(0.012, 0.014, 0.016);\n'
                       'if (P == 1) c = Col * float3(0.044, 0.048, 0.051);\n'
                       'return c;',
                  C3, ['Col', 'Part'], -400, 0)
    rm = custom(mat, 'int P = (int)(Part + 0.5); float r = 0.7, m = 0;\n'
                     'if (P == 1) r = 0.32; else if (P == 2) { r = 0.28; m = 1; } else if (P == 3) r = 0.04;\n'
                     'else if (P == 4 || P == 8) r = 0.2; else if (P == 5) r = 0.92; else if (P == 6) r = 0.55;\n'
                     'else if (P == 7) { r = 0.08; m = 0.6; } else if (P == 9) r = 0.85; else if (P == 14) r = 0.1;\n'
                     'else if (P >= 20) r = 0.85;\n'
                     'return float3(r, m, 0);', C3, ['Part'], -400, 300)
    em = custom(mat, 'int P = (int)(Part + 0.5);\n'
                     'if (P == 4) return Col * 0.4 + float3(1.0, 0.78, 0.5) * 9.0 * NK;\n'
                     'if (P == 7) return float3(0.12, 0.12, 0.12) + float3(1.0, 0.93, 0.8) * 7.0 * NK;\n'
                     'if (P == 8) return Col * (0.3 + 2.2 * NK);\n'
                     'if (P == 12) return float3(0.05, 1.0, 0.45) * 6.0;\n'
                     'if (P == 13) return float3(0.9, 0.95, 1.0) * 4.0;\n'
                     'if (P == 14) return Col * 3.0 * (1.0 + 1.5 * NK); if (P == 15) return Col * 0.25 * (1.0 + 1.5 * NK);\n'
                     'return float3(0, 0, 0);', C3, ['Col', 'Part', 'NK'], -400, 550)
    mel.connect_material_expressions(vc, '', base, 'Col')
    mel.connect_material_expressions(part, '', base, 'Part')
    mel.connect_material_expressions(part, '', rm, 'Part')
    mel.connect_material_expressions(vc, '', em, 'Col')
    mel.connect_material_expressions(part, '', em, 'Part')
    mel.connect_material_expressions(nk, '', em, 'NK')
    r = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 300)
    r.set_editor_property('r', True)
    r.set_editor_property('g', False)
    m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -150, 400)
    m.set_editor_property('r', False)
    m.set_editor_property('g', True)
    mel.connect_material_expressions(rm, '', r, '')
    mel.connect_material_expressions(rm, '', m, '')
    mel.connect_material_property(base, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(r, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(m, '', unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(em, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def props():
    """The browser city's street props: Import/citylife/props/*.glb (exported from the browser's own builders by
    export_props.mjs) and Import/citylife/props.glb (its Blender-built props), each a static mesh with M_Prop and a box
    collision, in /Game/CityLife/Props."""
    src = os.path.join(ROOT, 'citylife')
    files = [os.path.join(src, 'props', f) for f in sorted(os.listdir(os.path.join(src, 'props'))) if f.endswith('.glb')]
    files.append(os.path.join(src, 'props.glb'))
    p = unreal.InterchangeGenericAssetsPipeline()
    cm = p.get_editor_property('common_meshes_properties')
    setp(cm, 'use_full_precision_u_vs', True)
    setp(cm, 'recompute_normals', False)
    setp(cm, 'vertex_color_import_option', unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE)
    mp = p.get_editor_property('mesh_pipeline')
    setp(mp, 'build_nanite', False)
    setp(mp, 'generate_lightmap_u_vs', False)
    setp(mp, 'collision', False)
    setp(p.get_editor_property('material_pipeline'), 'import_materials', False)
    have = {str(a.asset_name) for a in reg.get_assets_by_path(PROPS, recursive=True) if a.asset_class_path.asset_name == 'StaticMesh'}
    for f in files:
        if os.path.basename(f) != 'props.glb' and os.path.basename(f)[:-4] in have:
            continue
        if os.path.basename(f) == 'props.glb' and 'hydrant' in have and 'dumpster' in have:
            continue
        run(f, PROPS, p)
    mat = prop_material()
    n = 0
    for a in reg.get_assets_by_path(PROPS, recursive=True):
        if a.asset_class_path.asset_name != 'StaticMesh':
            continue
        sm = a.get_asset()
        sm.set_material(0, mat)
        unreal.EditorStaticMeshLibrary.remove_collisions(sm)
        unreal.EditorStaticMeshLibrary.add_simple_collisions(sm, unreal.ScriptCollisionShapeType.BOX)
        eal.save_loaded_asset(sm)
        n += 1
    eal.save_directory(PROPS)
    log('props: %d meshes' % n)


if __name__ == '__main__' and os.environ.get('SB_VEH_MAT_ONLY') == '1':
    # rebuild M_Vehicle only (in place) and re-point the vehicle meshes at it
    tex = unreal.load_asset(VEH + '/T_VehicleAtlas') or [a for a in reg.get_assets_by_path(VEH, recursive=True) if a.asset_class_path.asset_name == 'Texture2D'][0].get_asset()
    m = vehicle_material(tex)
    for a in reg.get_assets_by_path(VEH, recursive=True):
        if a.asset_class_path.asset_name == 'StaticMesh':
            sm = a.get_asset(); sm.set_material(0, m); eal.save_loaded_asset(sm)
    log('vehicle material rebuilt')
elif __name__ == '__main__':
    vehicles()
    props()
    people()
    log('done')
