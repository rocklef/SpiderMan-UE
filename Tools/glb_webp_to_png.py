"""Re-pack a .glb so every EXT_texture_webp image is a PNG (Unreal's glTF importer does not read WebP).

usage: python glb_webp_to_png.py in.glb out.glb
The PNGs are appended to the binary buffer as new bufferViews; the old WebP views are dropped and the buffer compacted.
"""
import io
import json
import struct
import sys

from PIL import Image


def read_glb(path):
    data = open(path, 'rb').read()
    assert data[:4] == b'glTF'
    off, doc, bin_ = 12, None, b''
    while off < len(data):
        length, kind = struct.unpack('<I4s', data[off:off + 8])
        chunk = data[off + 8:off + 8 + length]
        if kind == b'JSON':
            doc = json.loads(chunk)
        elif kind == b'BIN\x00':
            bin_ = chunk
        off += 8 + length
    return doc, bin_


def write_glb(path, doc, bin_):
    js = json.dumps(doc, separators=(',', ':')).encode()
    js += b' ' * (-len(js) % 4)
    bin_ += b'\x00' * (-len(bin_) % 4)
    total = 12 + 8 + len(js) + 8 + len(bin_)
    with open(path, 'wb') as f:
        f.write(struct.pack('<4sII', b'glTF', 2, total))
        f.write(struct.pack('<I4s', len(js), b'JSON') + js)
        f.write(struct.pack('<I4s', len(bin_), b'BIN\x00') + bin_)


def main(src, dst):
    doc, bin_ = read_glb(src)
    views = doc['bufferViews']
    image_views = set()
    for img in doc.get('images', []):
        if img.get('mimeType') == 'image/webp':
            v = views[img['bufferView']]
            raw = bin_[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']]
            out = io.BytesIO()
            Image.open(io.BytesIO(raw)).save(out, 'PNG', optimize=False)
            image_views.add(img['bufferView'])
            img['bufferView'] = len(views)
            img['mimeType'] = 'image/png'
            views.append({'buffer': 0, 'byteLength': len(out.getvalue()), '_png': out.getvalue()})
    for tex in doc.get('textures', []):
        ext = tex.get('extensions', {}).pop('EXT_texture_webp', None)
        if ext is not None:
            tex['source'] = ext['source']
        if 'extensions' in tex and not tex['extensions']:
            del tex['extensions']
    for key in ('extensionsUsed', 'extensionsRequired'):
        if key in doc:
            doc[key] = [e for e in doc[key] if e != 'EXT_texture_webp']
            if not doc[key]:
                del doc[key]

    # compact: copy every live view into a new buffer (4-byte aligned), drop the old WebP views
    remap, new_views, new_bin = {}, [], bytearray()
    for i, v in enumerate(views):
        if i in image_views:
            continue
        payload = v.pop('_png', None)
        if payload is None:
            start = v.get('byteOffset', 0)
            payload = bin_[start:start + v['byteLength']]
        new_bin += b'\x00' * (-len(new_bin) % 4)
        v['byteOffset'] = len(new_bin)
        new_bin += payload
        remap[i] = len(new_views)
        new_views.append(v)
    doc['bufferViews'] = new_views
    for acc in doc.get('accessors', []):
        if 'bufferView' in acc:
            acc['bufferView'] = remap[acc['bufferView']]
        sp = acc.get('sparse')
        if sp:
            sp['indices']['bufferView'] = remap[sp['indices']['bufferView']]
            sp['values']['bufferView'] = remap[sp['values']['bufferView']]
    for img in doc.get('images', []):
        if 'bufferView' in img:
            img['bufferView'] = remap[img['bufferView']]
    doc['buffers'] = [{'byteLength': len(new_bin)}]
    write_glb(dst, doc, bytes(new_bin))
    print(f'{dst}: {len(image_views)} images converted, {len(new_bin) / 1e6:.1f} MB')


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
