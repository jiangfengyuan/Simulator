"""Import JRC urban-centre estimates with a spatial join. Standard library only.

Usage: python scripts/chronicle_centres.py <unzipped directory>
The GHS-UCDB 2025 footprint is fixed here. A historical amount within one of
these outlines is a reconstruction, never an administrative city account.
"""
from collections import defaultdict
import hashlib
import json
import sys
import math
import struct
from pathlib import Path
import sqlite3

from chronicle_model import CITIES, DATA


def mollweide(lat,lon):
    """ESRI:54009. The directory stores rounded thousandths of a degree."""
    r=6378137*math.sqrt(2)
    v=math.pi*math.sin(math.radians(lat/1000))
    t=math.radians(lat/1000)
    for _ in range(12):
        t-=(2*t+math.sin(2*t)-v)/(2+2*math.cos(2*t))
    return 2*r*math.radians(lon/1000)*math.cos(t)/math.pi, r*math.sin(t)


def contains(b,x,y):
    # Simple 2D little-endian MultiPolygon Geopackage binary, including holes.
    assert b[:4]==b'GP\x00\x03' and struct.unpack_from('<I',b,4)[0]==54009
    left,right,bottom,top=struct.unpack_from('<4d',b,8)
    if x<left or x>right or y<bottom or y>top:
        return False
    pos=40
    def next_int():
        nonlocal pos
        value=struct.unpack_from('<I',b,pos)[0]
        pos+=4
        return value
    def header(kind):
        nonlocal pos
        assert b[pos]==1
        pos+=1
        actual=next_int()
        assert actual==kind
        return next_int()
    points=memoryview(b)
    for _ in range(header(6)):
        inside=False
        for _ in range(header(3)):
            count=next_int()
            stop=pos+16*count
            x0,y0=struct.unpack_from('<dd',b,stop-16)
            for x1,y1 in struct.iter_unpack('<dd',points[pos:stop]):
                if (y0>y)!=(y1>y) and x < (x1-x0)*(y-y0)/(y1-y0)+x0:
                    inside=not inside
                x0,y0=x1,y1
            pos=stop
        if inside:
            return True
    assert pos==len(b)
    return False


def match_centres(db,cities):
    # GHS-WUP IDs and GHS-UCDB IDs are unrelated. Ground this linkage in
    # physical space and require a unique enclosing polygon. Never select
    # the nearest neighbour when a point falls outside all urban centres.
    points={i:mollweide(c[9],c[10]) for i,c in cities.items()}
    result={}
    for uid,blob,name,country,quality,birth,all_names in db.execute(
            'SELECT ID_UC_G0,geom,GC_UCN_MAI_2025,GC_CNT_GAD_2025,GC_PLS_SCR_2025,'
            'GC_UCB_YOB_2025,GC_UCN_LIS_2025 FROM GHSL_UCDB_THEME_GENERAL_CHARACTERISTICS_GLOBE_R2024A'):
        if not blob:continue
        xmin,xmax,ymin,ymax=struct.unpack_from('<4d',blob,8)
        for i,(x,y) in points.items():
            if xmin<=x<=xmax and ymin<=y<=ymax and contains(blob,x,y):
                assert i not in result
                result[i]=(uid,name,country,quality,birth,all_names)
    return result


ARCHIVE='https://jeodpp.jrc.ec.europa.eu/ftp/jrc-opendata/GHSL/GHS_UCDB_GLOBE_R2024A/GHS_UCDB_GLOBE_R2024A/V1-2/GHS_UCDB_GLOBE_R2024A_V1_2.zip'
CHECKS={
    'GHSL_UCDB_R2024_V1_2.pdf':'00dbf5ac9a44c59919106cbe01149aea2923e011e9bab0256fd1f9e818546260',
    'GHS_UCDB_GLOBE_R2024A.gpkg':'56e60b7cbfc776b23493d5684aa5d0d7d6940fc3dd9a3881fa52599f20fd80fc'
}
# Do not substitute the current combined border settlement or adjacent town.
EXCLUDE={29,74}


def values(db,theme,columns):
    query='SELECT ID_UC_G0,'+','.join(columns)+' FROM GHSL_UCDB_THEME_'+theme+'_GLOBE_R2024A'
    return {uid:dict(zip(columns,v)) for uid,*v in db.execute(query)}


def extract(db):
    matches=match_centres(db,CITIES)
    assert len(matches)==419 and matches[1][:2]==(8745,'Beijing')
    assert set(CITIES)-set(matches)=={96,99,172,219,349,400,406}
    assert matches[29][0]==11079 and matches[74][0]==3687
    years=range(1975,2025,5)
    built=values(db,'GHSL',[f'GH_BUS_{kind}_{y}' for y in years for kind in ('TOT','NRE')])
    income=values(db,'SOCIOECONOMIC',[f'SC_GDP_SUM_{y}' for y in years if y>=1990])
    by_zone=defaultdict(list)
    for i in sorted(matches):
        uid,name,_,quality,birth,_=matches[i]
        assert quality=='High' and len(name)>0
        if i not in EXCLUDE:
            by_zone[uid].append(i)
    for uid,ids in sorted(by_zone.items()):
        _,name,_,_,birth,_=matches[ids[0]]
        epochs=[]
        for y in years:
            if y<birth:
                continue
            total=built[uid][f'GH_BUS_TOT_{y}']
            nres=built[uid][f'GH_BUS_NRE_{y}']
            gdp=income[uid].get(f'SC_GDP_SUM_{y}')
            assert 0<=nres<=total and total>0 and (gdp is None or gdp>0)
            epochs.append([y,total,nres,gdp])
        if epochs:
            yield dict(zone=uid,zoneLabel=name,cities=ids,epochs=epochs)


def main(folder):
    for filename,expected in CHECKS.items():
        h=hashlib.sha256()
        with (folder/filename).open('rb') as stream:
            for block in iter(lambda:stream.read(1048576),b''):
                h.update(block)
        if h.hexdigest()!=expected:
            raise SystemExit(f'Unexpected file {filename}, check V1-2 from {ARCHIVE}')
    uri=(folder/'GHS_UCDB_GLOBE_R2024A.gpkg').resolve().as_uri()
    with sqlite3.connect(uri+'?mode=ro',uri=True) as db:
        output=list(extract(db))
    (DATA/'centres.jsonl').write_bytes(''.join(
        json.dumps(row,ensure_ascii=False,separators=(',',':'))+'\n' for row in output).encode('utf8'))
    print(len(output),'zones,',sum(len(r['cities']) for r in output),'places,',
          sum(len(r['epochs']) for r in output),'observations')


if __name__=='__main__':
    main(Path(sys.argv[1]))
