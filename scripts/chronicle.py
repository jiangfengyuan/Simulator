"""Compile the versioned, offline world history package or verify a checkout.

Run at repository root: python scripts/chronicle.py [--check]
Only the optional re-importers require non-standard modules.
"""
import argparse
from collections import Counter
import hashlib
import json
import re

from chronicle_model import (ACTIONS, AXES, CITIES, CODES, DATA, DOC, EDITION, EU, EVENTS, IDENTITIES,
                            KINDS, LABELS, NAMES, OUT, ROOT, ROUTES, RULES, SOURCES, YEARS,
                            key, read, references, region, rules_cpp, table)
from chronicle_facts import (MARKS_BY_ID, POPULATION, SCOPE_NAMES, metrics_cpp, slots, snapshots_cpp)
from chronicle_money import UNITS, money_cpp, tender
from chronicle_routes import (detailed_event, detailed_rule, expected_grid, partner_grid, unpack)
from chronicle_archive import (bibliography, catalogue, dossier, editions, quality, report, rules_document)

RELEASE=DATA/'v2'


def require(ok,error):
    if not ok:
        raise ValueError(error)


def pretty(obj):
    return json.dumps(obj,ensure_ascii=False,indent=2)+'\n'


def jsonlines(rows):
    return ''.join(json.dumps(row,ensure_ascii=False,separators=(',',':'),allow_nan=False)+'\n'
                   for row in rows)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def canonical(p):
    return p.read_bytes().replace(b'\r\n',b'\n')


def audit_inputs():
    retained={i for i,x in EDITION.items() if x['stage']=='base'}
    assert retained & CODES['CN']==CODES['CN']-{10,13,18}
    assert {15,24,5,8,28,29,30,31,32,33,424,425}.issubset(retained)
    assert all(EDITION[i]['stage']=='china' for i in (10,13,18))
    require(len(CITIES)==426 and len(CODES['CN'])==40,'Directory does not match this data version')
    require(len(ROUTES)==24 and len({r['industry'] for r in ROUTES})==22,'Route mismatch')
    require(len({r['id'] for r in RULES})==len(RULES),'Rule key collision')
    require(len(ACTIONS)==len(NAMES)==13,'Action mismatch')
    require(all(c==s['id'] and re.fullmatch('[a-zA-Z0-9_-]+',c)
                and not re.search(r'[?&](signature|token|__cf|expires|access_token)=',s['url'],re.I)
                and s['title'] and s['locator'] for c,s in SOURCES.items()),'Check evidence keys and links')
    require(set(int(m['city']) for m in table('local'))==set(CITIES),'Missing city trace')
    for name in ('urban','places','footprint','business','ports','metro','heritage','census-us'):
        require(all(r['city'] in CITIES for r in read(name)),name)
    for i in CITIES:
        periods=UNITS[i]
        require(periods and periods[0]['since']==19000101 and
                all(a['since']<b['since'] for a,b in zip(periods,periods[1:])),i)
        require(all(p['book'] and p['cash'] and p['scale']>0 and
                    set(p['refs'])<=SOURCES.keys() for p in periods),i)
        for obs in POPULATION[i]:
            require(0<obs['value']<150_000_000 and obs['source'] in SOURCES,obs)
        for local in MARKS_BY_ID[i]:
            require(local['when']<=20250101 and local['axis'] in AXES, local)
            references(local['sources'])
        for l in LABELS.get(i,[]):
            require(l['start']<l['end'],l)
    for r in read('inputs'):
        require(re.fullmatch('[a-f0-9]{64}',r['sha256']) and r['url'].startswith('https://'),r)
    for r in read('footprint'):
        require(r['city']!=29,r)
        for y,pop,area,built,wup,plaus in r['epochs']:
            require(y<=2024 and pop>0 and (area is None or 0<built<=area) and plaus in range(4),r)
    for rule in RULES:
        require(bool(rule['ops']) and bool(rule['kinds']),rule['id'])
        references(rule['sources'])
    zones=list(read('centres'))
    places=[i for z in zones for i in z['cities']]
    require(len({r['zone'] for r in zones})==len(zones)==400,'Unexpected UCDB zones')
    require(len(places)==len(set(places))==415 and set(places)<=CITIES.keys()
            and not set(places)&{29,74},'Unexpected UCDB match')
    for z in zones:
        require(all(y in range(1975,2025,5) and 0<=nres<=built and
                    ((gdp is None and y<1990) or (gdp and gdp>0 and y>=1990))
                    for y,built,nres,gdp in z['epochs']),z)


def audit_rows(rows,counts):
    require([(r['city'],r['year']) for r in rows]==[(i,y) for i in CITIES for y in YEARS],
            'Starts must be complete and in native index order')
    total=0
    for r in rows:
        i,y=r['city'],r['year']
        d=y*10000+101
        require(set(r['facts'])==set(AXES),r['asOf'])
        require(len(r['status'])==len(r['evidence'])==24,'Incomplete route evidence')
        if r['stage']!='base':
            require(not r['eligibleMask'] and not r['entryPartners'] and set(r['status'])=={'reserved'},(i,y))
        else:
            require(r['historicalStatus']==r['status'],(i,y))
        require(not (r['place'] in ('works','absent') and r['eligibleMask']),'Unbuilt location')
        for axis,track in r['facts'].items():
            for f in track:
                require(axis==f['axis'] and f['scope'] in SCOPE_NAMES and key(f['period'])<=d,f)
                require(f['text'] and f['refs'] and set(f['refs'])<=SOURCES.keys(),f)
        for f in r['retrospectivePopulation']:
            require(f['axis']=='population' and f['period']==str(y),f)
        for j,k in enumerate(KINDS):
            ok=r['status'][j] in ('open','conditional')
            require(ok==bool((1<<j)&r['eligibleMask']) and ok==(k in r['localRoutes']), (i,y,k))
            require(not ok or bool(r['evidence'][j]),(i,y,k))
            total+=1
        for k,dests in r['entryPartners'].items():
            require(k in r['localRoutes'] and i not in dests and dests==sorted(set(dests)),(i,y,k))
            require(all(EDITION[j]['stage']=='base' for j in dests),(i,y,k))
        require(tender(i,d)['basis']!='gap',('missing opening currency',i,y))
        if i in CODES['CN'] and y==1970:
            # No independent opening in any of the 40 places. Lhasa did not
            # undergo the 1956 conversion. The Feb 5 directive isn't in force
            # on Jan 1, and a surviving shop does not prove new-entry rights.
            reason='unverified' if i==419 else 'restricted'
            require(not r['eligibleMask'] and set(r['historicalStatus'])=={reason},(i,y))
        if i in (28,29,30) and y==1970:
            require('retail' in r['localRoutes'],(i,y))
    require(total==61_344 and len(rows)==2_556 and len(rows)*425==1_086_300,'Coverage mismatch')
    require(len(CODES['CN'])*len(YEARS)*len(KINDS)==5_760,'Mainland coverage mismatch')
    require(set(counts)==set(YEARS),'Incomplete cross-border check')


def place_entries():
    for i,c in CITIES.items():
        yield dict(id=i,name=c[1],english=c[2],modernRegion=c[3],geography=c[4],**EDITION[i],
                   geoNamesId=c[8],latE3=c[9],lonE3=c[10],
                   eras=LABELS.get(i,[]),identities=IDENTITIES.get(i,[]),
                   euStart=max(19901003,EU['DE']) if i in (180,181) else EU.get(c[4]),
                   euEndExclusive=20210101 if c[4]=='GB' else None)


def observations():
    for i in CITIES:
        for m in MARKS_BY_ID[i]:
            row=dict(m,city=i,refs=m['sources'].split(','),
                     routes=[KINDS[j-1] for j in unpack(m['kinds'])])
            del row['sources'],row['kinds']
            row.setdefault('scope','site' if 'whc' in m else 'city')
            yield row


def contexts():
    for row in table('context'):
        ids,eu=region(row['scope'])
        require(not eu and ids,row)
        yield dict(scope=row['scope'],cities=sorted(ids),axis=row['axis'],date=row['date'],
                   when=key(row['date']),endExclusive=key(row['until']),
                   text=row['fact'],refs=references(row['sources']).split(','))


def compile_all(check):
    audit_inputs()
    rows=[slots(i,y) for i in CITIES for y in YEARS]
    for r in rows:
        r['money']=tender(r['city'],r['year']*10000+101)
    counts={y:partner_grid(rows,y) for y in YEARS}
    audit_rows(rows,counts)
    artifacts={}
    errors=[]
    def output(p,text):
        path=p.relative_to(ROOT).as_posix()
        data=text.encode('utf-8')
        require(data.endswith(b'\n') and not re.search(br'[ \t]+\n',data),f'Whitespace in {path}')
        before=canonical(p) if p.exists() else b''
        if before!=data:
            if check:
                errors.append(path)
            else:
                p.parent.mkdir(parents=True,exist_ok=True)
                p.write_bytes(data)
        if p.parent==RELEASE:
            artifacts[path]=dict(sha256=digest(data),lines=text.count('\n'))
    def emit(filename,records):
        output(RELEASE/(filename+'.jsonl'),jsonlines(records))

    emit('starts',rows)
    emit('places',place_entries())
    emit('routes',ROUTES)
    emit('sources',(SOURCES[k] for k in sorted(SOURCES)))
    emit('observations',observations())
    emit('context',contexts())
    emit('centres',read('centres'))
    emit('money',(r for i in CITIES for r in UNITS[i]))
    emit('population',(dict(city=i,**r) for i in CITIES for r in POPULATION[i]))
    emit('rules',(detailed_rule(r) for r in RULES))
    emit('events',(detailed_event(r) for r in EVENTS))
    emit('coverage',quality(rows))

    for filename,content in (('snapshots',snapshots_cpp(rows)),('metrics',metrics_cpp()),
                             ('policy',rules_cpp()),('money',money_cpp())):
        output(OUT/(filename+'.inc'),content)
    output(ROOT/'tests/chronicle_expected.inc',expected_grid(rows))

    output(DOC/'SOURCES.md',bibliography())
    output(DOC/'POLICY.md',rules_document())
    output(DOC/'CITIES.md',catalogue(rows,counts))
    output(DOC/'EDITION.md',editions(rows))
    output(DOC/'COVERAGE.md',report(rows,counts))
    for i in CITIES:
        output(DOC/f'cities/{i:03d}.md',dossier(rows[(i-1)*len(YEARS):i*len(YEARS)]))
    extra={p.stem for p in (DOC/'cities').glob('*.md')}-{f'{i:03d}' for i in CITIES}
    require(not extra,'Unexpected city files: '+str(extra))

    inputs=[f for f in DATA.iterdir() if f.is_file() and f.suffix in ('.jsonl','.tsv')]
    inputs += [ROOT/p for p in ['src/world/cities.inc','src/world/history.inc','src/world/routes.cpp']]
    manifest=dict(schema=2,historicalThrough='2024-12-31',starts=list(YEARS),
                  asOfLocalTime='08:00',axes=AXES,scopeLabels=SCOPE_NAMES,actionLabels=dict(zip(ACTIONS,NAMES)),
                  totals=dict(cities=len(CITIES),profiles=len(rows),axes=len(rows)*len(AXES),
                              scopeCounts=dict(Counter(x for r in quality(rows) for x in r['scope'].values())),
                              emptyAxes=sum(not f for r in rows for f in r['facts'].values()),
                              routes=len(ROUTES),industries=len({r['industry'] for r in ROUTES}),
                              edition=dict(Counter(x['stage'] for x in EDITION.values())),
                              localChecks=len(rows)*len(KINDS),mainlandChecks=5760,
                              directedChecks=425*len(rows),directedStartsByYear=counts,
                              datedRules=len(RULES),events=len(EVENTS),sources=len(SOURCES),
                              manualNotes=sum(1 for _ in table('local')),
                              regionalNotes=sum(1 for _ in table('context'))),
                  normalizedInputHashes={p.relative_to(ROOT).as_posix():digest(canonical(p)) for p in sorted(inputs)},
                  files=dict(artifacts))
    output(RELEASE/'manifest.json',pretty(manifest))
    print(json.dumps(manifest['totals'],ensure_ascii=False))
    if errors:
        raise SystemExit('Stale outputs: '+', '.join(errors[:15])+'. Run python scripts/chronicle.py')
    print('History verification passed.' if check else 'History package written.')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true',help='validate all generated artifacts without writing')
    args=parser.parse_args()
    compile_all(args.check)
