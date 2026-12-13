"""Independent, bit-parallel check of the 426 * 425 directed choices for each origin year.

No transitive permission. The direction tested for a retailer is supplier -> store.
Only the ordinary shipment and service entries go through this table. The full
ownership matrix and any later dates are evaluated from the original rules.
"""
from collections import Counter, defaultdict
from functools import lru_cache

from chronicle_model import (ACTIONS, CITIES, KINDS, ROUTES, RULES, covered, identity, label,
                             array, inc, init, qs)

SHIPMENTS = ('farm','mine','factory','wholesale','freight','retail')
COUNT = len(CITIES)


def bits(ids):
    return sum(1<<(i-1) for i in ids)


def unpack(n):
    while n:
        low=n & -n
        yield low.bit_length()
        n-=low


def partner_grid(rows,year):
    t=year*10000+101
    starts={r['city']:r for r in rows if r['year']==year}
    assert len(starts)==COUNT
    existing=bits(i for i,r in starts.items() if r['stage']=='base' and r['place'] in ('settlement','town'))
    shared=defaultdict(int)
    for i,r in starts.items():
        shared[r['customs']]|=1<<(i-1)
    @lru_cache(maxsize=None)
    def group(scope):
        return bits(i for i in CITIES if covered(scope,i,t))
    operations={name:1<<ACTIONS.index(name) for name in ('goods','services','fx')}
    can=defaultdict(int)
    seen=defaultdict(int)
    forbidden=defaultdict(int)
    for rule in RULES:
        if not rule['start']<=t<rule['end']:
            continue
        for act,op in operations.items():
            if not rule['ops']&op:
                continue
            for k in unpack(rule['kinds']):
                idx=k-1
                kind=KINDS[idx]
                if (act=='goods' and kind not in SHIPMENTS) or (act=='services' and kind in SHIPMENTS):
                    continue
                if year<ROUTES[idx]['firstYear']:
                    continue
                src,dst=group(rule['src']),group(rule['dst'])
                if kind=='retail':
                    src,dst=dst,src
                for i in unpack(src & existing):
                    cell=(i,idx,act)
                    allowed=dst & existing & ~shared[starts[i]['customs']]
                    if rule['status']=='X':
                        forbidden[cell]|=allowed
                    elif rule['status'] in ('A','C'):
                        can[cell]|=allowed & ~seen[cell]
                    seen[cell]|=allowed
    def positive(i,k,what):
        return can[i,k,what] & ~forbidden[i,k,what]
    for i,row in starts.items():
        row['entryPartners']={}
        for k,kind in enumerate(KINDS):
            if not row['eligibleMask']&(1<<k):
                continue
            targets=positive(i,k,'goods' if kind in SHIPMENTS else 'services') & positive(i,k,'fx')
            assert not targets&(1<<(i-1)) and targets.bit_length()<=COUNT
            if targets:
                row['entryPartners'][kind]=list(unpack(targets))
    return sum(len(set(j for partners in row['entryPartners'].values() for j in partners))
               for row in starts.values())


def union_mask(row):
    return bits({j for partners in row['entryPartners'].values() for j in partners})


def expected_grid(rows):
    # Use 7 words per unique target set instead of writing 26 million booleans.
    masks={0:0}
    def key(data):
        return masks.setdefault(data,len(masks))
    indices=[]
    for row in rows:
        indices.append('{'+init(*(key(bits(row['entryPartners'].get(k,()))) for k in KINDS))+'}')
    assert len(masks)<65536
    words=['{{'+','.join(hex((v>>(64*b))&((1<<64)-1))+'ULL' for b in range(7))+'}}' for v in masks]
    return inc([array('TargetSet','targetSets',words),array('StartPair','startPairs',indices)])


def detailed_rule(rule):
    def group(criterion):
        ids,eu=criterion
        return dict(fixed=sorted(ids) if len(ids)<COUNT else '*',unionAtDate=eu)
    return dict(id=rule['id'],begin=rule['start'],endExclusive=rule['end'],
                rawBegin=rule.get('from'),rawEnd=rule.get('until'),
                source=group(rule['src']),target=group(rule['dst']),
                routes=[KINDS[i-1] for i in unpack(rule['kinds'])],
                actions=[ACTIONS[i-1] for i in unpack(rule['ops'])],
                status=rule['status'],form=rule['form'],condition=rule['condition'],
                refs=rule['sources'].split(','))


def detailed_event(r):
    return dict(id=r['id'],scope=r['scope'],cities=[i for i in CITIES if covered(r['where'],i,r['when'])],
                date=r['date'],published=r['published'] if r['announce'] else None,
                begin=r['when'],endExclusive=r['expires'],axis=r['axis'],fact=r['fact'],
                routes=[KINDS[i-1] for i in unpack(r['kinds'])],
                model=dict(effect=r['effect'],reachPoints=r['mods'][0],creditBps=r['mods'][1],
                           delayHours=r['mods'][2],talentPoints=r['mods'][3]),
                refs=r['sources'].split(','))
