import unreal
for n in ('TA_WallC', 'TA_WallN', 'TA_WallH'):
    a = unreal.load_asset('/Game/City/Tex/' + n)
    st = a.get_editor_property('source_textures')
    info = [len(st)]
    for f in ('blueprint_get_size_x', 'blueprint_get_size_y', 'get_array_size', 'get_num_slices'):
        try: info.append('%s=%s' % (f, getattr(a, f)()))
        except Exception as e: info.append('%s:x' % f)
    unreal.log_warning('SB_ARR %s %s' % (n, info))
