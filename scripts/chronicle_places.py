"""Optional offline verification of place matches. Requires lxml.

These are small extracts of numerical data and original classifications.
The primary build, chronicle.py, uses the reviewed JSONL tables, never the HTML.
Pass a cache containing WHC XML, the reference tables and reading/{id}.html.gz
from the exact page revisions in places.jsonl. No downloading, no network.
"""
import gzip
import math
import re
import sys
import unicodedata
from pathlib import Path

from lxml import etree, html

from chronicle_import import DATA, cities, jsonfile

LOCATIONS = {c[0]: c for c in cities()}
OTHER = {55:'George Town, Penang', 59:'Phuket (city)', 63:'Haiphong', 70:'Cebu City',
         71:'Davao City', 82:'Bengaluru', 93:'Chittagong',
         130:'Sanaa', 169:'Luxembourg City', 171:'Cork (city)',
         175:'Frankfurt', 255:'Varna, Bulgaria', 261:'Newark, New Jersey',
         266:'Charlotte, North Carolina', 267:'Orlando, Florida', 268:'Tampa, Florida',
         269:'Raleigh, North Carolina', 275:'Columbus, Ohio', 277:'Kansas City, Missouri',
         280:'Austin, Texas', 282:'Nashville, Tennessee', 286:'San Jose, California', 289:'Portland, Oregon',
         290:'Sacramento, California', 291:'Oakland, California', 294:'Phoenix, Arizona',
         297:'Anchorage, Alaska', 306:'Halifax, Nova Scotia', 307:'Victoria, British Columbia',
         314:'San José, Costa Rica', 318:'Kingston, Jamaica', 319:'Nassau, Bahamas',
         327:'Salvador, Bahia', 331:'Córdoba, Argentina',
         348:'Georgetown, Guyana', 359:'Tripoli, Libya', 364:'Kano (city)',
         399:'Gold Coast, Queensland', 400:'Darwin, Northern Territory',
         406:'Queenstown, New Zealand', 423:'Ürümqi', 424:'Mountain View, California',
         425:'Cupertino, California'}


def norm(el):
    return ' '.join(el.text_content().split())


def document(path):
    data = path.read_bytes()
    if path.suffix == '.gz':
        data = gzip.decompress(data)
    text = data.decode('utf8')
    rev = int(re.search(r'"wgRevisionId":(\d+)', text)[1])
    d = html.fromstring(text)
    for node in d.xpath('//sup | //style | //script'):
        node.drop_tree()
    return d, rev


def tables(d):
    for t in d.xpath('//table'):
        yield [[norm(c) for c in row.xpath('./td|./th')] for row in t.xpath('.//tr')]


def places(path):
    seen = set()
    for i, c in LOCATIONS.items():
        d, rev = document(path/'reading'/f'{i}.html.gz')
        title = d.xpath('string(//title)').split(' - Wikipedia')[0]
        assert title == OTHER.get(i, c[2]), (i, title)
        assert rev not in seen
        seen.add(rev)
        row = dict(city=i, title=title, revision=rev)
        # Do not concatenate census areas or combine historical boundaries.
        sets = []
        for tbl in d.xpath('//table'):
            if not re.search(r'(table-pale|us-census-pop|infobox.*census|historical-populations)',
                             tbl.get('class', '')):
                continue
            vals = {}
            for tr in tbl.xpath('.//tr'):
                cells = [norm(t) for t in tr.xpath('./td|./th')]
                for a in (0, 3, 6):
                    if (len(cells) > a+1 and re.fullmatch(r'(?:18|19|20)\d\d', cells[a])
                            and re.fullmatch(r'[0-9][0-9., ]*', cells[a+1])):
                        year = int(cells[a])
                        count = int(re.sub(r'\D', '', cells[a+1]))
                        if 'in thousands' in norm(tbl)[:70]:
                            count *= 1000
                        if 1860 <= year <= 2024 and count > 0:
                            if year in vals and vals[year] != count:
                                row.setdefault('conflicts',{}).setdefault(year,[vals[year]]).append(count)
                            else:
                                vals[year] = count
            if vals:
                for year in row.get('conflicts', {}):
                    vals.pop(year, None)
                sets.append(dict(sorted(vals.items())))
        if sets:
            row['table'] = 1
            row['estimates'] = sets[0]
        yield row


def clean(s):
    return ''.join(v for v in unicodedata.normalize('NFKD', s).lower() if v in 'abcdefghijklmnopqrstuvwxyz')


def metro(path):
    d, rev = document(path/'metro.html')
    assert rev == 1390938592
    names = {clean(c[2]): i for i, c in LOCATIONS.items()}
    names.update({'bengaluru':82, 'delhi':80, 'sanfranciscobayarea':285, 'washingtondc':262})
    found = {}
    for n, cells in enumerate(next(tables(d))[1:]):
        if n == 232:  # Valencia, Venezuela
            continue
        for idx in (1, 2, 3):
            if re.match(r'^\d{4}', cells[idx]):
                break
        assert re.match(r'^\d{4}', cells[idx])
        if idx != 1:  # rowspan of city when several systems serve that city
            i = names.get(clean(cells[1]))
        year = int(cells[idx][:4])
        if i and year <= 2024 and (i not in found or year < found[i]['opened']):
            found[i] = dict(city=i, opened=year, system=cells[0], row=n+1)
    assert found[34]['opened'] == 1927 and found[1]['opened'] == 1971
    return [found[i] for i in sorted(found)]


def ports(path):
    d, rev = document(path/'ports.html')
    assert rev == 1387057621
    rows = list(tables(d))[4]
    assert rows[0][19:21] == ['2010','2009']
    chosen = {1:2, 2:52, 3:14, 4:4, 5:13, 6:3, 7:45, 8:10, 9:99,
              11:161, 12:28, 13:166, 14:15, 16:284, 21:31, 22:60,
              24:257, 26:64, 27:176, 36:69, 38:210, 40:18, 45:34, 53:103}
    for no, i in sorted(chosen.items(), key=lambda r:r[1]):
        row = rows[no]
        annual = {year:int(cell.replace(',', '')) for year, cell in zip(rows[0][5:], row[5:])
                  if year.isnumeric() and 1990 <= int(year) <= 2024 and re.fullmatch(r'[0-9][0-9,]*',cell)}
        assert '2009' in annual
        yield dict(city=i, port=row[1], row=no, thousandTEU=annual)


def heritage(path):
    # One representative point, same ISO and <12 km. No backdating later extensions.
    d = etree.parse(str(path/'unesco.xml'), etree.XMLParser(resolve_entities=False, no_network=True))
    zh = etree.parse(str(path/'unesco-zh.xml'), etree.XMLParser(resolve_entities=False, no_network=True))
    names = {r.findtext('id_number'): r.findtext('site') for r in zh.findall('row')}
    selected = []
    for r in d.findall('row'):
        if (r.findtext('category') != 'Cultural' or r.findtext('secondary_dates')
            or len(r.findall('geolocations/poi')) != 1 or int(r.findtext('date_inscribed')) > 2024):
            continue
        p = r.find('geolocations/poi')
        lat, lon = float(p.findtext('latitude')), float(p.findtext('longitude'))
        near = [(round(math.hypot(lat-c[-3]/1000,
                       (lon-c[-2]/1000)*math.cos(math.radians(lat)))*111,1), i)
                for i, c in LOCATIONS.items() if c[4] == p.findtext('iso2').upper()]
        if not near:
            continue
        km, i = min(near)
        if km <= 12:
            selected.append(dict(city=i, whc=int(r.findtext('id_number')),
                                 year=int(r.findtext('date_inscribed')), distanceKm=km,
                                 title=names.get(r.findtext('id_number')) or r.findtext('site')))
    return sorted(selected, key=lambda r: (r['city'], r['year'], r['whc']))


if __name__ == '__main__':
    cache = Path(sys.argv[1])
    for name, fn in [('places',places), ('metro',metro), ('ports',ports), ('heritage',heritage)]:
        result = list(fn(cache))
        print(name, len(result))
        jsonfile(DATA/(name+'.jsonl'),result)
