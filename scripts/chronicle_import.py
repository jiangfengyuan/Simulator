"""Optional, offline re-import of the source workbooks. The game never needs Python.
Usage: python scripts/chronicle_import.py path/to/source-cache
The workbook readers (xlrd 2.0.2 and openpyxl 3.x) are only used by this maintainer tool.
"""
import csv
import hashlib
import io
import json
import re
import sys
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'data/chronicle'
YEARS = (1920, 1950, 1970, 1990, 2001, 2010)
WDI = ('SP.URB.TOTL.IN.ZS', 'SP.POP.1564.TO.ZS', 'IT.CEL.SETS.P2', 'IT.MLT.MAIN.P2',
       'EG.ELC.ACCS.ZS', 'SE.SEC.ENRR', 'SP.DYN.LE00.IN', 'SL.AGR.EMPL.ZS', 'IT.NET.USER.ZS')
WB = 'https://api.worldbank.org/v2/country/all/indicator/{}?format=json&per_page=24000'
UN = 'https://population.un.org/wup/assets/Download/'
US = 'https://www2.census.gov/library/working-papers/1998/demo/pop-twps0027/tab{}.txt'


def cities():
    for row in (ROOT/'src/world/cities.inc').read_text('utf-8').splitlines()[2:]:
        yield json.loads('['+row.strip()[1:-2]+']')


def table(name):
    with (DATA/name).open(encoding='utf-8-sig', newline='') as stream:
        yield from csv.DictReader((s for s in stream if not s.startswith('#')), delimiter='\t')


def jsonfile(path, rows):
    path.write_bytes(''.join(json.dumps(row, ensure_ascii=False, separators=(',', ':'))+'\n'
                             for row in rows).encode('utf-8'))


def numeric(v):
    # Files report thousands, rounded here to displayed persons. Zero/null is no observation.
    return int(round(v*1000)) if isinstance(v, (float, int)) and v > 0 else None


def urban(file):
    import openpyxl
    import xlrd
    with zipfile.ZipFile(file('wup2018.zip', UN+'Archive/WUP2018-Excel-files.zip')) as z:
        first = xlrd.open_workbook(file_contents=z.read('WUP2018-F12-Cities_Over_300K.xls')).sheet_by_index(0)
    assert first.row_values(16)[8:23] == list(range(1950, 2021, 5))
    old = {int(r[3]): (r[4], [numeric(v) for v in r[8:23]], r[5])
           for r in (first.row_values(i) for i in range(17, first.nrows)) if r[3] and r[4]}
    book = openpyxl.load_workbook(file('wup2025.xlsx', UN+'Cities/WUP2025-F21-DEGURBA-Cities_Pop.xlsx'),
                                  read_only=True, data_only=True)
    rows = book['Data'].iter_rows(values_only=True)
    assert list(map(int, next(rows)[11:61])) == list(range(1975, 2025))
    new = {int(r[6]): (r[7], [numeric(v) for v in r[11:61]], r[2], r[5])
           for r in rows if r[5] and r[6]}
    book.close()
    early = {int(r['id']): r for r in table('urban-1920.tsv')}
    keys = list(table('urban-keys.tsv'))
    assert len(keys) == 426
    a, b = set(), set()
    for c, k in zip(cities(), keys):
        assert (c[0], c[1]) == (int(k['city']), k['name'])
        i, j = int(k['F12_2018']), int(k['F21_2025'])
        entry = {'city': c[0]}
        if c[0] in early:
            r = early[c[0]]
            entry['UN69'] = [int(r['page']), r['scope'], *[None if r[str(y)] == '-' else
                                int(r[str(y)])*1000 for y in (1920, 1950)]]
        if i:
            assert i not in a
            a.add(i)
            entry['F12'] = [i, old[i][0], old[i][1], str(old[i][2] or '')]
        if j:
            assert j not in b and new[j][3] == c[4]
            b.add(j)
            entry['F21'] = [j, new[j][0], new[j][1], str(new[j][2] or '')]
        yield entry


def us_census(file):
    names = {c[0]: c[2] for c in cities() if c[4]=='US'}
    names.update({257:'New York', 262:'Washington'})
    result = {}
    for year, tab in ((1920, 15), (1950, 18), (1970, 20), (1990, 22)):
        rows = file('tab%d.txt' % tab, US.format(tab)).read_text('latin1').splitlines()
        for line in rows:
            hit = re.match(r'^\s*(\d+)\s+(.+?)\s+([0-9]{1,3}(?:,\d{3})+)\s+',line)
            if not hit:
                continue
            rank, place, n = hit.groups()
            for i, name in names.items():
                if not re.match(re.escape(name)+r'(?: city|,| CDP|-Davidson| municipality| borough)', place, re.I):
                    continue
                if i == 277 and ', MO' not in place or i == 289 and ', OR' not in place:
                    continue
                if i == 275 and ', OH' not in place or i == 261 and ', NJ' not in place:
                    continue
                assert (i,year) not in result
                result[i,year] = dict(city=i, year=year, persons=int(n.replace(',','')), table=tab,
                                     rank=int(rank), label=place.split('..')[0].strip(' .*/1234'))
    return [result[k] for k in sorted(result)]


def indicators(file):
    codes = set(c[4] for c in cities())
    by_key = {(iso,y): {} for iso in codes for y in range(1960,2025)}
    for key in WDI:
        filename = key+'.json' if key != 'IT.NET.USER.ZS' else 'WDI-IT.json'
        header, values = json.loads(file(filename, WB.format(key)).read_text(encoding='utf-8-sig'))
        assert header['pages']==1 and len(values)==header['total']
        for obs in values:
            assert obs['indicator']['id']==key
            iso, y, value = obs['country']['id'], int(obs['date']), obs['value']
            if (iso,y) in by_key and value is not None:
                by_key[iso,y][key] = round(value, 3)
    for iso, y in sorted(by_key):
        if by_key[iso,y]:
            yield {'market':iso, 'year':y, 'series':by_key[iso,y]}


def money(file):
    base = 'https://raw.githubusercontent.com/unicode-org/cldr/release-47/'
    license_text = file('cldr-license.txt',base+'LICENSE').read_text(encoding='utf-8')
    (DATA/'UNICODE-LICENSE.txt').write_bytes(license_text.replace('\r\n','\n').encode('utf-8'))
    src = ET.parse(file('supplementalData.xml', base+'common/supplemental/supplementalData.xml'))
    codes = {c[4] for c in cities()}
    for r in src.findall('./currencyData/region'):
        iso = r.get('iso3166')
        if iso in codes:
            for m in r.findall('currency'):
                if m.get('tender')=='false' or m.get('from','')>'2024-12-31' or m.get('to','9999')<'1919':
                    continue
                yield dict(market=iso, code=m.get('iso4217'), since=m.get('from'), until=m.get('to'))


def built_environment(file):
    """JRC backcasts and measured grid footprint. Never infer an area before 1975."""
    import openpyxl
    cities_by_code={}
    for source in (DATA/'urban.jsonl').read_text(encoding='utf8').splitlines():
        obs=json.loads(source)
        if 'F21' in obs:
            cities_by_code[obs['F21'][0]]=obs
    url=('https://jeodpp.jrc.ec.europa.eu/ftp/jrc-opendata/GHSL/GHS_WUP_MTUC_GLOBE_R2025A/'
         'V1-1/GHS_WUP_MTUC_GLOBE_R2025A_V1_1_statistics.zip')
    with zipfile.ZipFile(file('mtuc.zip',url)) as z:
        xlsx=io.BytesIO(z.read('GHS_WUP_MTUC_MT_GLOBE_R2025A_v1_1.xlsx'))
    book=openpyxl.load_workbook(xlsx,read_only=True,data_only=True)
    rows=book['UC_STATS'].values
    assert list(next(rows))[5:9]==['AREA_km2','Year','POP','BU_km2']
    history={}
    for r in rows:
        _,uid,name,_,_,area,y,pop,built,*_=r
        obs=cities_by_code.get(uid)
        if not obs or y>2024:
            continue
        i=obs['city']
        # Macao is merged with Zhuhai. Keep its published identifier in the
        # concordance only. No apportionment of a cross-border city.
        if i==29:
            continue
        if y>=1975:
            benchmark=obs['F21'][2][y-1975]
            assert not benchmark or abs(benchmark-round(pop))<=1, (uid,y)
        row=history.setdefault(i,dict(city=i,urbanId=uid,label=name,epochs=[]))
        assert r[-1] in (0,1,2,3)
        row['epochs'].append([y,round(pop),area,round(built,3) if built is not None else None,
                              r[-2],r[-1]])
    book.close()
    for i,r in sorted(history.items()):
        assert len({p[0] for p in r['epochs']})==len(r['epochs'])
        r['epochs'].sort()
        yield r


def comparisons(file):
    # Modern identifiers are retrieval keys, not territorial or legal assertions.
    codes = {c[4] for c in cities()}
    def csv_rows(name, url):
        with file(name,url).open(encoding='utf-8-sig',newline='') as stream:
            yield from csv.DictReader(stream)
    iso = list(csv_rows('iso-codes.csv',
           'https://raw.githubusercontent.com/datasets/country-codes/main/data/country-codes.csv'))
    short = {r['ISO3166-1-Alpha-3']:r['ISO3166-1-Alpha-2'] for r in iso}
    name = {r['CLDR display name']:r['ISO3166-1-Alpha-2'] for r in iso}
    name.update({'Bosnia-Herzegovina':'BA','Czech Republic':'CZ','Slovak Republic':'SK',
                 'Democratic Republic of the Congo':'CD','Venezuala':'VE','Turkey':'TR',
                 'United Kingdom':'GB','Republic of the Congo':'CG','Ivory Coast':'CI',
                 'Burma':'MM','United States':'US'})
    assert codes <= set(short.values())
    selected = {y-d for y in YEARS for d in range(0,11)}
    data = {}
    def add(m,y,k,v):
        if m in codes and y in selected and v is not None:
            row = data.setdefault((m,y),{})
            assert k not in row or row[k]==v,(m,y,k,v,row.get(k))
            row[k] = v
    url = 'https://raw.githubusercontent.com/datasets/historical-adoption-of-technology/master/'
    file('chat-package.json',url+'datapackage.json')
    for obs in csv_rows('chat.csv',url+'data/historical-adoption-of-technology.csv'):
        m = name.get(obs['country_name'])
        year = int(obs['year'])
        for key in ('telephone','railline','newspaper','tv','elecprod'):
            if obs[key].strip() and float(obs[key])>=0:
                add(m,year,key,round(float(obs[key])))
    for k,chart in (('regimes','political-regime'),('edu','average-years-of-schooling'),
                    ('literacy','cross-country-literacy-rates'),
                    ('school','mean-years-of-schooling-long-run'),
                    ('cityshare','long-term-urban-population-region'),('population','population'),
                    ('life','life-expectancy'),('primary','primary-enrollment-selected-countries')):
        base='https://ourworldindata.org/grapher/'+chart
        file('owid-'+k+'.json',base+'.metadata.json')
        for obs in csv_rows('owid-'+k+'.csv',base+'.csv'):
            value=list(obs.values())[-1]
            if not value or not obs['Code']:
                continue
            year=int(obs['Year'])
            if k in ('school','cityshare','population','life','primary') and year not in (
                    1910,1913,1915,1919,1940,1945,1949):
                continue
            add(short.get(obs['Code']),year,k, value if k=='regimes' else
                int(float(value)) if k=='population' else round(float(value),3))
    import openpyxl
    book=openpyxl.load_workbook(file('mpd.xlsx','https://doi.org/10.34894/INZBF2'),
                                 read_only=True,data_only=True)
    for code,_,_,year,gdp,_ in book['Full data'].iter_rows(min_row=2,values_only=True):
        if year in (1910,1913,1915,1918) and gdp:
            add(short.get(code),year,'mpd',round(gdp))
    book.close()
    for (m,y),v in sorted(data.items()):
        yield {'market':m,'year':y,'series':v}


def main(path):
    inputs = []
    def file(name, url):
        target = path/name
        if name=='mpd.xlsx' and not target.exists():
            target=path.parent/'world-data'/name
        inputs.append(dict(file=name, url=url, sha256=hashlib.sha256(target.read_bytes()).hexdigest()))
        return target
    for kind, extract in [('urban',urban), ('census-us',us_census), ('indicators',indicators),
                          ('currency',money), ('comparisons',comparisons),
                          ('footprint',built_environment)]:
        records=list(extract(file))
        print(kind, len(records))
        jsonfile(DATA/(kind+'.jsonl'),records)
    for name, url in (
      ('unesco.xml','https://whc.unesco.org/en/list/xml/'),
      ('canada30.pdf','https://publications.gc.ca/collections/collection_2017/statcan/CS98-1931-10.pdf'),
      ('unesco-zh.xml','https://whc.unesco.org/zh/list/xml/'),
      ('FDI2010.pdf','https://documents1.worldbank.org/curated/en/826251468341077303/pdf/643710WP0Inves00Box0361535B0PUBLIC0.pdf'),
      ('DB2010.pdf','https://archive.doingbusiness.org/content/dam/doingBusiness/media/Annual-Reports/English/DB10-FullReport.pdf'),
      ('DB2014.pdf','https://documents1.worldbank.org/curated/en/115171468330898480/pdf/Doing-business-2014-understanding-regulations-for-small-and-medium-size-enterprises.pdf'),
    ):
        file(name,url)
    jsonfile(DATA/'inputs.jsonl', sorted(inputs,key=lambda r:r['file']))


if __name__ == '__main__':
    main(Path(sys.argv[1]))
