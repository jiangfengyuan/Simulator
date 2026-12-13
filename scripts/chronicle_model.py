"""Offline compiler for the dated place, evidence and permission tables. Standard library only."""
from collections import defaultdict
from datetime import date
import csv
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT/'data/chronicle'
OUT = ROOT/'src/chronicle'
DOC = ROOT/'docs/chronicle'
YEARS = (1920,1950,1970,1990,2001,2010)
KINDS = ('farm','mine','factory','power','water','build','wholesale','retail','freight','food',
         'hotel','software','telecom','bank','property','rental','research','repair','school',
         'care','media','sports','broker','fund')
ACTIONS = ('local','goods','services','branch','joint','stake','acquire','fx','remit','exit',
           'licence','mandate','funding')
AXES = {'society':'社会历史','econ':'经济金融','politics':'政治与制度',
        'culture':'文化','tech':'技术','population':'人口'}
CAT = ('town','works','absent')
NAMES = ('本地开业','货物出口','跨境服务','新设网点','新设合资','少数参股','收购控制','贸易结算','利润汇回','退出转让',
         '专营许可','持牌合作','投资换汇')
EU = {'BE':19580101,'DE':19580101,'FR':19580101,'IT':19580101,'LU':19580101,'NL':19580101,
      'DK':19730101,'IE':19730101,'GB':19730101,'GR':19810101,'ES':19860101,'PT':19860101,
      'AT':19950101,'FI':19950101,'SE':19950101,'CZ':20040501,'EE':20040501,'HU':20040501,
      'LV':20040501,'LT':20040501,'MT':20040501,'PL':20040501,'SK':20040501,'SI':20040501,
      'BG':20070101,'RO':20070101,'HR':20130701}
UNBOUNDED = 99991231


def table(name):
    with (DATA/(name+'.tsv')).open(encoding='utf-8-sig', newline='') as f:
        for row in csv.DictReader((s for s in f if not s.startswith('#')), delimiter='\t'):
            if None in row or None in row.values():
                raise ValueError(f'Column count in {name}: {row}')
            yield row


def read(name):
    for row in (DATA/(name+'.jsonl')).read_text('utf-8').splitlines():
        yield json.loads(row)


def unique(rows, key):
    output = {}
    for row in rows:
        k=key(row)
        if k in output:
            raise ValueError(f'Duplicate {k}')
        output[k]=row
    return output


def by_city(name):
    return unique(read(name), lambda x:x['city'])


def key(stamp, default=UNBOUNDED):
    """Coarse dates only affect play after the period ends, never backdate them."""
    if stamp in ('','-'):
        return default
    v = list(map(int,stamp.split('-')))
    if len(v) == 1:
        d = date(v[0]+1,1,1)
    elif len(v)==2:
        d = date(v[0]+int(v[1]==12),1 if v[1]==12 else v[1]+1,1)
        date(*v,1)
    else:
        d = date(*v)
    return d.year*10000+d.month*100+d.day


def day(n):
    return f'{n//10000:04}-{n//100%100:02}-{n%100:02}'


def qs(value):
    return json.dumps(value,ensure_ascii=False,separators=(',',':'))


def init(*items):
    return '{'+','.join(qs(v) if isinstance(v,str) else str(v) for v in items)+'}'


def inc(rows):
    return '// Generated offline by scripts/chronicle.py. See docs/chronicle/SOURCES.md.\n'+''.join(rows)


def array(typename,name,rows):
    return 'static const '+typename+' '+name+'[] = {\n'+''.join('    '+s+',\n' for s in rows)+'};\n'


def load_cities():
    raw=(ROOT/'src/world/cities.inc').read_text('utf8').splitlines()[2:]
    a=[json.loads('['+s.strip()[1:-2]+']') for s in raw]
    assert [c[0] for c in a]==list(range(1,427))
    return {c[0]:c for c in a}


def route_details():
    raw=(ROOT/'src/world/routes.cpp').read_text('utf8')
    block=raw.split('constexpr Route routes[] = {',1)[1].split('};',1)[0]
    block=re.sub(r'\b(\d+)\*(\d+)\b',lambda m:str(int(m[1])*int(m[2])),block)
    rows=[json.loads('['+s+']') for s in re.findall(r'\{([^{}]+)\}', block)]
    assert len(rows)==len(KINDS) and all(len(r)==19 for r in rows)
    return [dict(id=k,key=KINDS[k],cli=r[0],industry=r[1],business=r[2],
                 firstYear=r[16],starter=r[18],highBarrier=r[17]>0) for k,r in enumerate(rows)]


def in_eu(i,when):
    return when>=EU.get(CITIES[i][4],UNBOUNDED) and (CITIES[i][4]!='GB' or when<20210101) and (
        i not in (180,181) or when>=19901003)


def mask(s,fields):
    if s=='*':
        return (1<<len(fields))-1
    names=set(s.split(','))
    if fields is KINDS and 'goods' in names:
        names.remove('goods')
        names.update(('factory','wholesale','retail'))
    return sum(1<<fields.index(name) for name in names)


def region(s):
    ids=set()
    eu=False
    for value in s.split(','):
        if value=='*':
            ids.update(CITIES)
        elif value=='EU':
            eu=True
        elif re.fullmatch('[A-Z]{2}',value):
            group=CODES[value]
            assert group,value
            ids.update(group)
        elif '-' in value:
            a,b=map(int,value.split('-'))
            ids.update(range(a,b+1))
        else:
            ids.add(int(value))
    assert (ids or eu) and ids<=set(CITIES)
    return frozenset(ids),eu


def edition():
    """Editorial release scope, independent of historical rights or borders."""
    places={}
    for row in table('edition'):
        ids,eu=region(row['scope'])
        assert not eu and row['stage'] in ('base','china','region') and row['selection']
        for i in ids:
            assert i not in places,('duplicate edition decision',i)
            places[i]=dict(stage=row['stage'],selection=row['selection'])
    assert places.keys()==CITIES.keys(),('unclassified',CITIES.keys()-places.keys())
    return places


def covered(scope,i,t):
    ids,eu=scope
    return i in ids or (eu and in_eu(i,t))


def provenance():
    sources=unique(table('evidence'),lambda r:r['id'])
    for i,row in by_city('places').items():
        assert row['revision']>0
        code=f'P{i}'
        assert code not in sources
        sources[code]=dict(id=code,grade='S',title='英语维基百科贡献者 · '+row['title'],
                           locator='城市史、地名、产业或人口表。固定修订 '+str(row['revision']),
                           url='https://en.wikipedia.org/w/index.php?oldid='+str(row['revision']))
    for row in read('tram'):
        rev=row['rev']
        chapter={'asia':'Asia','south':'South America','africa':'Africa','europe':'Europe',
                 'ocean':'Oceania'}.get(row['chapter'],row['chapter'].replace('_',' '))
        code='TR'+str(rev)
        title='英语维基百科贡献者 · '+chapter+' 有轨交通沿革'
        source=dict(id=code,grade='S',title=title,
                    locator='地点与牵引方式列。按年采纳，重复区段不累计。固定修订 '+str(rev),
                    url='https://en.wikipedia.org/w/index.php?oldid='+str(rev))
        assert sources.setdefault(code,source)==source
    for code,record in sources.items():
        assert record['grade'] in ('P','S','D') and record['url'].startswith('https://'), (code,record['url'])
    return sources


def references(ids):
    assert ids
    for source in ids.split(','):
        assert source in SOURCES,source
    return ids


def schedule():
    rules=[]
    known=set()
    for row in table('rules'):
        assert row['id'] not in known
        known.add(row['id'])
        start,end=key(row['from']),key(row['until'])
        assert 10000000<start<end and row['status'] in ('X','U','C','A')
        rules.append(dict(row,start=start,end=end,src=region(row['origin']),dst=region(row['target']),
                          kinds=mask(row['routes'],KINDS),ops=mask(row['actions'],ACTIONS)))
        references(row['sources'])
    # The US surveys establish observed local trades, not a new law or
    # general licence. Only named jurisdictions with matching rows qualify.
    for index,field,start,kinds,form in (
            ('dealers-us','page',19110101,'retail,wholesale','普通商品商号'),
            ('industry-us','page',19200101,'factory','一般制造企业'),
            ('retail-us','page29',19300101,'retail','独立零售店')):
        for a in table(index):
            i=int(a['city'])
            assert CITIES[i][4]=='US'
            if index=='dealers-us':
                codes=('US317' if int(a[field])<=205 else 'US318')+',USLAW,USSBA'
                trade='零售及批发等经营者'
            elif index=='industry-us':
                codes='US19,USOWN,USLAW,USSBA'
                trade='制造业场所'
            else:
                codes='US29,USSOLO,USSBA'
                trade='零售店和业主'
            condition=(f'普查第{a[field]}页列有本地{trade}。限有经营资格的本地业主，依当期市、州或特区要求登记，'
                       '不含特许、专营商品和进出口授权。')
            rules.append(dict(id=f'{index}-{i}',start=start,end=UNBOUNDED,
                              src=region('*'),dst=region(str(i)),kinds=mask(kinds,KINDS),ops=1,
                              status='C',form=form,condition=condition,sources=references(codes)))
    # A cross-section, not a permanent statute. Use the benchmark to establish
    # a model company only around its survey, never to grant a special permit.
    for i,r in BUSINESS.items():
        if 'DB10' not in r:
            continue
        rules.append(dict(id='db'+str(i),start=20090601,end=20100601,src=region('*'),dst=region(str(i)),
                          kinds=mask('goods',KINDS),ops=1,status='C',form='本地普通商工有限责任企业',
                          condition=f'本地投资者在样本城市登记。世行案例约{r["steps"]}道程序、{r["days"]}天，仅普通商工，不含专营、外资或其他城市。',
                          sources='DB10,DB14'))
    return rules


def historical_events():
    result=[]
    for row in table('events'):
        t=key(row['date'])
        pub=key(row['published'],0)
        end=key(row['through'])
        assert pub<=t<end and 19000000<t<=20250101 and row['axis'] in AXES,row
        references(row['sources'])
        mods=tuple(int(row[k]) for k in ('reach','credit','delay','talent'))
        assert not any(mods) or end!=UNBOUNDED
        result.append(dict(row,when=t,announce=pub,expires=end,where=region(row['scope']),
                           kinds=mask(row['routes'],KINDS),mods=mods))
    assert len(set(e['id'] for e in result))==len(result)
    return sorted(result,key=lambda r:(r['when'],r['id']))


def labels():
    d=defaultdict(list)
    for r in table('places-time'):
        i=int(r['city'])
        references(r['sources'])
        start,end=key(r['first']),key(r['until'])
        assert i in CITIES and end>start and (not d[i] or d[i][-1]['end']==start)
        assert r['category'] in CAT
        d[i].append(dict(r,start=start,end=end))
    return dict(d)


def label(i,t):
    return next((r for r in LABELS.get(i,[]) if r['start']<=t<r['end']),None)


def identities():
    result=defaultdict(list)
    for r in table('identities'):
        ids,eu=region(r['scope'])
        assert not eu and (r['name'] or r['market']) and bool(r['market'])==bool(r['customs'])
        references(r['sources'])
        a,b=key(r['from']),key(r['until'])
        assert a<b
        for i in sorted(ids):
            result[i].append(dict(r,start=a,end=b))
    return dict(result)


def identity(i,t,field):
    if field=='name' and label(i,t):
        return label(i,t)['label']
    return next((r[field] for r in IDENTITIES.get(i,[]) if r['start']<=t<r['end'] and r[field]),
                CITIES[i][{'name':1,'market':3,'customs':4}[field]])


def evidence_at(i,t):
    place=label(i,t)
    if place and place['category']!='town':
        return [None]*len(KINDS)
    matches=[None]*len(KINDS)
    for rule in LOCAL[i]:
        if not rule['start']<=t<rule['end'] or not covered(rule['dst'],i,t):
            continue
        if not covered(rule['src'],i,t):
            continue
        for k in range(len(KINDS)):
            if (rule['status']!='X' and t//10000<ROUTES[k]['firstYear']):
                continue
            if (rule['kinds']&(1<<k) and
                    (matches[k] is None or (rule['status']=='X' and matches[k]['status']!='X'))):
                matches[k]=rule
    return matches


def rules_cpp():
    groups={}
    def group(s):
        return groups.setdefault(s,len(groups))
    arr=[]
    for r in RULES:
        arr.append(init(group(r['src']),group(r['dst']),r['start'],r['end'],r['kinds'],r['ops'],
                        r['id'],r['status'],r['form'],r['condition'],r['sources']))
    events=[init(group(r['where']),r['when'],r['announce'],r['expires'],r['kinds'],
                 *r['mods'],r['id'],r['date'],r['axis'],r['fact'],r['effect'],r['sources']) for r in EVENTS]
    scopes=[]
    for ids,eu in groups:
        bits=[0]*7
        for i in ids:
            bits[(i-1)//64]|=1<<((i-1)%64)
        scopes.append('{{'+','.join(hex(n)+'ULL' for n in bits)+'},'+str(int(eu))+'}')
    times=[init(i,e['start'],e['end'],CAT.index(e['category'])+1,e['label'],
                e['detail'],e['sources']) for i,r in LABELS.items() for e in r]
    accessions=[]
    for i,c in CITIES.items():
        t=EU.get(c[4],0)
        accessions.append(str(max(t,19901003) if i in (180,181) else t))
    ids=[init(i,e['start'],e['end'],e['name'],e['market'],e['customs'],e['sources'])
         for i in sorted(IDENTITIES) for e in IDENTITIES[i]]
    releases=[init(('base','china','region').index(EDITION[i]['stage']),EDITION[i]['selection'])
              for i in CITIES]
    return inc([array('Release','releases',releases),array('Scope','scopes',scopes),array('int','unionDates',accessions),
                array('Rule','rules',arr),array('Change','changes',events),
                array('Era','eras',times),array('Identity','identities',ids)])


CITIES=load_cities()
ROUTES=route_details()
CODES=defaultdict(set)
for _id,_c in CITIES.items():
    CODES[_c[4]].add(_id)
assert len(CODES['CN'])==40
EDITION=edition()
BUSINESS=by_city('business')
SOURCES=provenance()
LABELS=labels()
IDENTITIES=identities()
RULES=schedule()
EVENTS=historical_events()
LOCAL={i:[r for r in RULES if r['ops']&1 and (r['dst'][1] or i in r['dst'][0])] for i in CITIES}
