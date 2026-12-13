"""Convert Natural Earth's public-domain land outlines to offline map triangles."""
import argparse
import hashlib
import struct
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def rings(data):
    pos = 100
    while pos < len(data):
        words = struct.unpack_from('>i', data, pos+4)[0]
        pos += 8
        shape, *box, count, n = struct.unpack_from('<i4d2i', data, pos)
        assert shape == 5
        offsets = struct.unpack_from('<%di' % count, data, pos+44) + (n,)
        for i, end in zip(offsets, offsets[1:]):
            points = []
            for index in range(i, end-1):
                x, y = struct.unpack_from('<dd', data, pos+44+count*4+16*index)
                point = (round(x*100), round(-y*100))
                if not points or points[-1] != point:
                    points.append(point)
            if len(points)>2 and max(y for x,y in points)<8000:
                yield points
        pos += words*2


def cross(a, b, c):
    return (b[0]-a[0])*(c[1]-a[1]) - (c[0]-a[0])*(b[1]-a[1])


def triangulate(p):
    # The one inner lake ring is omitted at world scale.
    if sum(cross((0, 0), a, b) for a, b in zip(p, p[1:]+p[:1])) < 0:
        return
    while len(p)>2:
        for i in range(len(p)):
            a, b, c = p[i-2], p[i-1], p[i]
            turn = cross(a, b, c)
            if turn < 0:
                continue
            if turn == 0:
                del p[i-1]
                break
            if any(cross(a,b,x)>=0 and cross(b,c,x)>=0 and cross(c,a,x)>=0 for x in p if x not in (a,b,c)):
                continue
            yield a+b+c
            del p[i-1]
            break
        else:
            raise ValueError('check polygon orientation or precision')


def main(path):
    with zipfile.ZipFile(path) as z:
        coords = z.read('ne_110m_land.shp')
    lines = ['// Natural Earth 1:110m land. Public domain. See scripts/world-land.py.',
             '// SHA256 ' + hashlib.sha256(coords).hexdigest()]
    for shell in rings(coords):
        for tri in triangulate(shell):
            lines.append('    {' + ','.join(map(str,tri)) + '},')
    assert len(lines)>4000
    name = ROOT / 'frontend/business/land.inc'
    name.parent.mkdir(exist_ok=True)
    name.write_bytes(('\n'.join(lines)+'\n').encode('ascii'))
    print('map triangles', len(lines)-2)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    main(parser.parse_args().archive)
