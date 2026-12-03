# Prints sRGB / compression settings of the suit textures (base colour 8/11, metal-rough 9/12, normal 10/13).
import unreal
for n in ('Image_8', 'Image_9', 'Image_10', 'Image_11', 'Image_12', 'Image_13'):
    t = unreal.load_asset('/Game/Characters/Spiderman/spiderman/Textures/' + n)
    unreal.log_warning('SB_TEX %s srgb=%s compression=%s flipgreen=%s' % (n, t.get_editor_property('srgb'),
                       t.get_editor_property('compression_settings'), t.get_editor_property('flip_green_channel')))
