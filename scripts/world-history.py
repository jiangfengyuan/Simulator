"""Reduce attributed offline datasets to dated integer records. Python stdlib only."""
import argparse
import collections
import csv
import hashlib
import io
import json
import re
import xml.etree.ElementTree as xml
import zipfile
from decimal import Decimal as D, ROUND_HALF_EVEN
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'src' / 'world'
FIRST, LAST = 1919, 2024
MISSING = -2147483647
INDICATORS = ['PA.NUS.FCRF', 'FR.INR.LEND', 'FP.CPI.TOTL.ZG', 'NY.GDP.MKTP.KD.ZG', 'NY.GDP.PCAP.KD']


def integer(v, scale=1):
    return int((D(v)*scale).to_integral_value(rounding=ROUND_HALF_EVEN))


def economic_data(folder, markets):
    rows = collections.defaultdict(lambda: [0, MISSING, MISSING, MISSING, 0, 0, 0])
    codes = {'TWN': 'TW'}
    for i, indicator in enumerate(INDICATORS):
        api = json.loads((folder/(indicator + '.json')).read_text(encoding='utf-8-sig'), parse_float=D)
        assert api[0]['pages'] == 1 and len(api[1]) == api[0]['total']
        for item in api[1]:
            assert item['indicator']['id'] == indicator
            iso = item['country']['id']
            year = int(item['date'])
            if iso not in markets or not FIRST <= year <= LAST:
                continue
            codes[item['countryiso3code']] = iso
            value = item['value']
            if value is None:
                continue
            if i == 0:
                # Sub-micro values can indicate retrospectively rescaled currencies.
                # Do not convert a zero or near-zero series into a zero-cost market.
                if value < D('0.0001'):
                    continue
                rows[iso, year][0] = integer(value, 1000000)
            else:
                rows[iso, year][i] = integer(value, 1 if i == 4 else 100)
    with zipfile.ZipFile(folder/'mpd.xlsx') as book:
        strings = [''.join(n.itertext()).strip() for n in xml.fromstring(book.read('xl/sharedStrings.xml'))]

        def sheet(number):
            with book.open('xl/worksheets/sheet%d.xml' % number) as stream:
                for _, row in xml.iterparse(stream):
                    if not row.tag.endswith('}row'):
                        continue
                    values = {}
                    for cell in row:
                        v = cell.find('{*}v')
                        if v is not None and v.text:
                            values[re.sub('[0-9]+', '', cell.get('r'))] = (
                                strings[int(v.text)] if cell.get('t') == 's' else v.text)
                    yield values
                    row.clear()

        for record in sheet(5):
            if record.get('A') not in codes or not record.get('D', '').isdigit():
                continue
            iso, year = codes[record['A']], int(record['D'])
            if FIRST <= year <= LAST and ('E' in record or 'F' in record):
                rows[iso, year][5:] = [integer(record.get(k, '0')) for k in ('E', 'F')]
        refs = ['# Maddison Project Database 2023 · References', '',
                'Jutta Bolt and Jan Luiten van Zanden, [MPD 2023](https://doi.org/10.34894/INZBF2), '
                '[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).',
                'Bibliographic entries from both source sheets, with whitespace and layout normalized.', '']
        for n in (2, 7):
            for i, cells in enumerate(sheet(n)):
                if cells:
                    text = ' · '.join(' '.join(value.split()) for value in cells.values())
                    text = text.replace('<', '&lt;').replace('>', '&gt;')
                    refs.append(('## ' if i == 0 else '- ') + text)
            refs.append('')
        (ROOT / 'docs/mpd-references.md').write_bytes('\n'.join(refs).encode('utf-8'))
    return rows


def policy_rates(folder, markets):
    output = []
    with zipfile.ZipFile(folder/'policy.zip') as z:
        c = csv.reader(io.TextIOWrapper(z.open('WS_CBPOL_csv_col.csv'), encoding='utf-8-sig'))
        header = next(c)
        months = [(i, int(d.replace('-', ''))) for i, d in enumerate(header)
                  if re.fullmatch(r'[0-9]{4}-[0-9]{2}', d) and int(d[:4]) <= LAST]
        for line in c:
            iso = line[header.index('REF_AREA')]
            if line[0] != 'M' or iso not in markets | {'XM'}:
                continue
            previous = MISSING
            for i, date in months:
                rate = integer(line[i], 100) if line[i] and D(line[i]).is_finite() else MISSING
                if previous != rate:
                    output.append((iso, date, rate))
                    previous = rate
    return sorted(output)


def exchange_rates(folder, markets):
    """Store month-end quotes in millionths. A gap stays a gap, never backfilled."""
    path = folder/'fx.zip'
    records = {}
    with zipfile.ZipFile(path) as z:
        c = csv.reader(io.TextIOWrapper(z.open('WS_XRU_csv_col.csv'), encoding='utf-8-sig'))
        header = next(c)
        months = [(i, (int(d[:4])-1900)*12+int(d[5:])-1) for i, d in enumerate(header)
                  if re.fullmatch(r'[0-9]{4}-[0-9]{2}', d) and FIRST <= int(d[:4]) <= LAST]
        for line in c:
            iso = line[header.index('REF_AREA')]
            if line[0] != 'M' or line[header.index('COLLECTION')] != 'E' or iso not in markets | {'XM'}:
                continue
            unit = line[header.index('CURRENCY')]
            assert iso not in records and len(unit) == 3 and unit.isalpha()
            assert line[header.index('UNIT_MULT')] == '0'
            points = {}
            for i, month in months:
                if line[i]:
                    x = D(line[i])
                    # Discontinuous extreme inflation needs its own event and unit
                    # mapping. Exclude quotes beyond the playable ledger range.
                    if x.is_finite() and D('0.000001') <= x <= D('2000000'):
                        points[month] = integer(x, 1000000)
            if points:
                records[iso] = unit, points
    values, index, observed = [], [], 0
    for iso, (unit, points) in sorted(records.items()):
        start, end = min(points), max(points)+1
        index.append('    {"%s","%s",%d,%d,%d},' % (iso, unit, start, end, len(values)))
        values.extend(points.get(k, 0) for k in range(start, end))
        observed += len(points)
    lines = ['// BIS end-of-month exchange rates. See docs/world-sources.md.',
             '// fx.zip SHA256 ' + hashlib.sha256(path.read_bytes()).hexdigest(),
             'static const MonthlyFx series[] = {', *index, '};',
             'static const Amount exchange[] = {']
    for i in range(0, len(values), 12):
        lines.append('    ' + ','.join(str(x) for x in values[i:i+12]) + ',')
    lines.append('};')
    (DEST/'exchange.inc').write_bytes(('\n'.join(lines)+'\n').encode('ascii'))
    print('BIS month-end observations', observed, 'markets', len(records))


def main(folder):
    cities = (DEST / 'cities.inc').read_text(encoding='utf-8').splitlines()[2:]
    markets = {json.loads('['+s.strip()[1:-2]+']')[4] for s in cities}
    exchange_rates(folder, markets)
    annual = economic_data(folder, markets)
    policy = policy_rates(folder, markets)
    assert len(annual) > 9000 and len(policy) > 1000
    out = ['// Generated by scripts/world-history.py. Sources and licences in docs/world-sources.md.']
    for filename in ['mpd.xlsx', 'policy.zip'] + [s+'.json' for s in INDICATORS]:
        out.append('// ' + filename + ' SHA256 ' + hashlib.sha256((folder/filename).read_bytes()).hexdigest())
    out.append('static const YearRow history[] = {')
    for (iso, year), values in sorted(annual.items()):
        assert 0 <= values[0] < 10**17
        assert all(-2**31 < n < 2**31 for n in values[1:])
        out.append('    {"%s",%d,%s},' % (iso, year, ','.join('NA' if n == MISSING else str(n) for n in values)))
    out.extend(['};', 'static const PolicyRow rates[] = {'])
    for iso, date, rate in policy:
        out.append('    {"%s",%d,%s},' % (iso, date, 'NA' if rate == MISSING else str(rate)))
    out.append('};')
    (DEST/'history.inc').write_bytes(('\n'.join(out)+'\n').encode('utf-8'))
    print('Annual rows', len(annual), 'monthly policy changes', len(policy))
    print('Observed values by series', [sum(r[i] not in ([0] if i in (0, 4, 5, 6) else [MISSING])
                                                  for r in annual.values()) for i in range(7)])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('data', type=Path)
    main(parser.parse_args().data)
