"""Prepares the browser city textures for Unreal (Tools/city_materials.py imports the result).

three.js samples with flipY (v = 0 is the image bottom) and Unreal with v = 0 at the top, so every image is flipped
vertically; the exported UVs then sample the same texels. The stacked wall sheets (square layers one above the other)
are split into one PNG per layer for the Texture2DArrays.

  python -I prep_city_textures.py     -> Import/tex_ue/*.png
"""
import os
from PIL import Image

SRC = 'C:/Users/ASUS/spiderbench/public/assets/city/tex/'
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Import', 'tex_ue')
FLAT = ['asphalt_col.png', 'asphalt_nrm.png', 'asphalt_macro.png', 'asphalt_decals.webp', 'sidewalk_col.png',
        'sidewalk_nrm.png', 'curb_col.webp', 'interiors.png', 'signs.png', 'markings.png', 'noise.png', 'detail_nrm.png']
STACKS = {'walls_col.jpg': ('wallC', 1024), 'walls_nrm.webp': ('wallN', 512), 'walls_hao.jpg': ('wallH', 512)}


def main():
    os.makedirs(OUT, exist_ok=True)
    for f in FLAT:
        im = Image.open(SRC + f)
        im.transpose(Image.FLIP_TOP_BOTTOM).save(os.path.join(OUT, os.path.splitext(f)[0] + '.png'))
    for f, (name, size) in STACKS.items():
        im = Image.open(SRC + f).convert('RGB')
        w = im.width
        for i in range(round(im.height / w)):
            layer = im.crop((0, i * w, w, (i + 1) * w))
            if w != size:
                layer = layer.resize((size, size), Image.LANCZOS)
            layer.transpose(Image.FLIP_TOP_BOTTOM).save(os.path.join(OUT, '%s_%02d.png' % (name, i)))
    print('wrote', len(os.listdir(OUT)), 'textures to', os.path.abspath(OUT))


if __name__ == '__main__':
    main()
