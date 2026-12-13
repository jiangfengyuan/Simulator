"""Historical accounting units, cash and dated model conversions.

Source priority is deliberate. A local bulletin can supersede a territorial
currency code. CLDR is a code history, not authority to exchange or invest.
The scales are ledger denominators (millionths), never observed FX quotes.
"""
from collections import defaultdict
from datetime import date, timedelta

from chronicle_model import CITIES, UNBOUNDED, YEARS, array, day, inc, init, key, read, references, region, table

# Pre-euro units per EUR, in millionths. Currency membership is a separate
# question from the EU customs/trade perimeter and legal tender in cash.
EURO={'AT':('ATS',1999,13760300),'BE':('BEF',1999,40339900),'DE':('DEM',1999,1955830),
      'ES':('ESP',1999,166386000),'FI':('FIM',1999,5945730),'FR':('FRF',1999,6559570),
      'IE':('IEP',1999,787564),'IT':('ITL',1999,1936270000),'LU':('LUF',1999,40339900),
      'NL':('NLG',1999,2203710),'PT':('PTE',1999,200482000),'GR':('GRD',2001,340750000),
      'SI':('SIT',2007,239640000),'MT':('MTL',2008,429300),'SK':('SKK',2009,30126000),
      'EE':('EEK',2011,15646600),'LV':('LVL',2014,702804),'LT':('LTL',2015,3452800),
      'HR':('HRK',2023,7534500),'MC':('FRF',1999,6559570)}
# Preserve the nominal scales used by the game's BIS/WDI series.
REBASE={'TRL':10**12,'MXP':10**9,'PLZ':10**10,'ROL':10**10,'TMM':5*10**9,'AZM':5*10**9,
        'BYR':10**10,'ZMK':10**9,'GHC':10**10,'ILP':10**10,'ILR':10**9,
        'RUR':10**9,'VEB':10**9,'ECS':25*10**9,'SVC':8750000}


def intervals():
    specific=defaultdict(list)
    registry=defaultdict(list)
    for row in table('money'):
        ids,eu=region(row['scope'])
        a,b=key(row['from']),key(row['until'])
        assert not eu and a<b and 0<int(row['scale'])<=4*10**15
        assert row['rateMode'] in ('model','series')
        for i in sorted(ids):
            specific[i].append((a,b,row['book'],int(row['scale']),row['rateMode'],
                                references(row['sources']),row['from']))
    for row in read('currency'):
        end=row['until']
        # CLDR's 'to' includes the last day. A later primary issue may
        # supersede it immediately, as cash transitions sometimes overlap.
        last=key((date.fromisoformat(end)+timedelta(days=1)).isoformat()) if end else UNBOUNDED
        registry[row['market']].append((key(row['since']),last,row['code']))
    return specific,registry


def schedule():
    specific,registry=intervals()
    for i,c in CITIES.items():
        iso=c[4]
        reviewed,registry_rows=specific[i],registry[iso]
        cuts={19000101,20020101}
        for start,end,*_ in reviewed+registry_rows:
            cuts.update([start,end])
        euro=EURO.get(iso)
        if euro:
            cuts.add(euro[1]*10000+101)
        previous=None
        for d in sorted(x for x in cuts if 19000101<=x<=20241231):
            manual=next((r for r in reviewed if r[0]<=d<r[1]),None)
            codes=[r for r in registry_rows if r[0]<=d<r[1]]
            scale=1000000
            observed=''
            if manual:
                _,_,code,scale,mode,refs,observed=manual
                cash=code
                basis='review'
            elif euro and d>=euro[1]*10000+101:
                code='EUR'
                cash=euro[0] if d<20020101 else 'EUR'
                refs='EURDATE,'+('HR23' if iso=='HR' else 'EURO99,EUR')
                mode,basis='series','euro'
            elif codes:
                # Use the directory's continuing unit if available. CLDR
                # lists multiple currencies for e.g. Panama and Cuba.
                code=next((r[2] for r in codes if r[2]==c[5]),codes[0][2])
                cash=code
                scale=REBASE.get(code,1000000) if (code!='RUR' or iso=='RU') else 1000000
                refs,basis='CLDR','code'
                mode='series' if code==c[5] or code in REBASE or code in ('USD','GBP','EUR','VEF') else 'model'
                if euro and euro[0]==code:
                    scale,mode=euro[2],'series'
                    refs+=',EURDATE,'+('HR23' if iso=='HR' else 'EUPAR' if euro[1]==1999 else 'BIS')
            else:
                # A gap is not an invitation to backdate the present unit.
                code=cash='本地记账单位（'+iso+'）'
                refs,mode,basis='CLDR','model','gap'
            entry=(code,cash,scale,mode,refs,basis)
            if entry==previous:
                continue
            previous=entry
            yield dict(city=i,since=d,book=code,cash=cash,scale=scale,
                       rateMode=mode,basis=basis,reported=observed or day(d),
                       refs=references(refs).split(','))


UNITS=defaultdict(list)
for entry in schedule():
    UNITS[entry['city']].append(entry)


def tender(i,d):
    return next(r for r in reversed(UNITS[i]) if r['since']<=d)


def money_cpp():
    # Frozen from v1's currency() across all six starts. Validation must
    # still reject a tampered opening multiplier in a read-only source file.
    old={r['market']:[int(r[str(y)]) for y in YEARS] for r in table('v1-scales')}
    assert set(old)=={c[4] for c in CITIES.values()} and len(old)==144
    legacy=['{'+init(*old[c[4]])+'}' for c in CITIES.values()]
    entries=[init(i,r['since'],r['book'],r['cash'],r['scale'],int(r['rateMode']=='model'),
                  int(r['basis']=='gap'),','.join(r['refs']))
             for i in CITIES for r in UNITS[i]]
    return inc([array('UnitPeriod','unitPeriods',entries),array('OldScales','oldScales',legacy)])
