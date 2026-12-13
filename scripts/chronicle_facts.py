"""Build the six evidence tracks. Missing observations stay missing.

Only completed reference periods enter simulation. Same-year measurements are
kept separately for retrospective research. No interpolation across series.
"""
from collections import Counter, defaultdict
from functools import lru_cache
import re

from chronicle_model import (AXES, BUSINESS, CITIES, EDITION, EVENTS, IDENTITIES, KINDS, ROOT, ROUTES, SOURCES, YEARS,
                             array, by_city, covered, day, evidence_at, identity, inc, init, key, label,
                             mask, read, references, region, table, unique)

MARKS = {'s':('society',''), 'u':('culture','school,research'), 'c':('culture','media,sports,hotel'),
         'e':('econ','retail,wholesale'), 'i':('econ','factory,freight'), 'f':('econ','bank,broker,fund'),
         'r':('tech','software,research,telecom'), 't':('tech','freight,wholesale'),
         'h':('society','care'), 'p':('politics',''), 'q':('econ','')}
AGG = {
    'SP.URB.TOTL.IN.ZS':('society','城镇人口占比','%','WDI'),
    'SL.AGR.EMPL.ZS':('society','农业就业占比','%','WDI'),
    'SP.DYN.LE00.IN':('society','出生时预期寿命','岁','WDI'),
    'cityshare':('society','历史城镇人口估计占比','%','HYDE'),
    'life':('society','出生时预期寿命估计','岁','LIFE'),
    'school':('culture','15至64岁平均受教育年限估计','年','LEE'),
    'primary':('culture','小学净入学率估计','%','PRIM'),
    'SP.POP.1564.TO.ZS':('population','15至64岁人口占比','%','WDI'),
    'IT.NET.USER.ZS':('tech','互联网使用人口占比','%','WDI'),
    'IT.CEL.SETS.P2':('tech','每百人移动电话订阅','户','WDI'),
    'IT.MLT.MAIN.P2':('tech','每百人固定电话订阅','户','WDI'),
    'EG.ELC.ACCS.ZS':('tech','通电人口占比','%','WDI'),
    'SE.SEC.ENRR':('culture','中学毛入学率','%','WDI'),
    'edu':('culture','25岁及以上平均受教育年限','年','EDU'),
    'literacy':('culture','成人识字率','%','LIT'),
    'newspaper':('culture','日报发行量','份','CHAT'),
    'tv':('culture','电视机存量','台','CHAT'),
    'telephone':('tech','电话数量','部','CHAT'),
    'railline':('tech','铁路里程','公里','CHAT'),
    'elecprod':('tech','发电量','千瓦时','CHAT'),
    'regimes':('politics','RoW比较分类','','VD'),
    'mpd':('econ','可比人均产出','国际元（2011）','MPD'),
    'income':('econ','人均国内生产总值','美元（2015年不变价）','WDI'),
    'growth':('econ','实际增长率','%','WDI'),
    'lending':('econ','贷款利率','%','WDI'),
    'inflation':('econ','消费价格涨幅','%','WDI'),
    'populationK':('population','人口','千人','MPD'),
    'population':('population','人口估计','人','POP')
}
ROW = {'Electoral autocracy':'选举型威权','Closed autocracy':'封闭型威权',
       'Electoral democracy':'选举型民主','Liberal democracy':'自由民主'}
SCOPE_NAMES = {'census':'普查市域','metro':'集聚区','grid':'网格城市','table':'地方人口表（边界待核）',
               'backcast':'网格城市回推',
               'port':'海关所列口岸华民','threePorts':'汉口、武昌、汉阳三镇华民',
               'customs':'海关辖区',
               'city':'当地','market':'经济体','regional':'区域','site':'附近遗产点',
               'terrain':'选址地区','outline':'固定网格范围'}
# Aliases for exact series keys in the original WDI download.
SERIES = {'income':'NY.GDP.PCAP.KD','growth':'NY.GDP.MKTP.KD.ZG',
          'lending':'FR.INR.LEND','inflation':'FP.CPI.TOTL.ZG'}
# Avoid applying the later urban agglomeration to pre-construction years.
FIRST = {74:2006,80:1931,91:1967,106:1924,312:1975,323:1960,363:1981,390:1965,398:1926,399:1959}


def records():
    data=defaultdict(dict)
    for name in ('indicators','comparisons'):
        for r in read(name):
            data[r['market'],r['year']].update(r['series'])
    cpp=(ROOT/'src/world/history.inc').read_text('utf8').split('static const PolicyRow')[0]
    for line in cpp.splitlines():
        m=re.match(r'\s*\{"([A-Z]{2})",([0-9]{4}),([-\d,NA]+)\}',line)
        if not m:
            continue
        iso,y,raw=m.groups()
        fx,rate,cpi,growth,income,mpd,population=raw.split(',')
        series=data[iso,int(y)]
        for k,n in (('lending',rate),('growth',growth),('inflation',cpi)):
            if n!='NA':
                series[k]=int(n)/100
        for k,n in (('income',income),('mpd',mpd),('populationK',population)):
            if int(n)>0:
                series[k]=int(n)
    assert data['CN',2009]['growth']==9.41 and data['CN',1950]['populationK']==546815
    return data


def municipal_cases():
    seen=set()
    for item in table('municipal'):
        i=int(item['city'])
        when=key(item['survey'])
        assert (i,when) not in seen and i in CITIES and EDITION[i]['stage']=='base'
        seen.add((i,when))
        steps,days=int(item['steps']),int(item['days'])
        assert 0<steps<=days and 0<float(item['costPct'])
        yield dict(city=i,date=item['survey'],start=when,source=references(item['source']),
                   page=int(item['page']),steps=steps,days=days,costPct=float(item['costPct']))


MUNICIPAL=list(municipal_cases())


def towns():
    marks=defaultdict(list)
    for row in table('local'):
        i=int(row['city'])
        assert i in CITIES and len(row['fact'])>=4
        axis=MARKS[row['type']][0]
        tags=row['routes']  # only reviewed examples, never all events in an industry
        marks[i].append(dict(when=key(row['date']),date=row['date'],axis=axis,
                             kinds=mask(tags,KINDS) if tags else 0,description=row['fact'],
                             sources=references(row['sources']),type=row['type']))
    # US historical surveys have their own territorial definitions. Never
    # add a metropolitan total to a city total, or treat sites as firms.
    def survey(i,year,code,page,scope,description,**series):
        when=str(year)
        marks[i].append(dict(when=key(when),date=when,axis='econ',kinds=0,type='q',
                             description=description+f'（原书第{page}页）',
                             sources=references(code),scope=scope,series=series,
                             locator=f'p.{page} {series["place"]}'))
    for a in MUNICIPAL:
        i=a['city']
        description=(f"世行本地公司案例约{a['steps']}道程序、{a['days']}天，"
                     f"费用占人均收入{a['costPct']}%，只作样本，不含外资")
        survey(i,a['date'],a['source'],a['page'],'city',description,
               place=CITIES[i][2],steps=a['steps'],days=a['days'],costPct=a['costPct'])
        marks[i][-1]['description']=description+f"（PDF第{a['page']}页）"
    for a in table('dealers-us'):
        i=int(a['city'])
        male,female=int(a['male']),int(a['female'])
        code='US317' if int(a['page'])<=205 else 'US318'
        survey(i,1910,code,a['page'],'city',
               f'十岁及以上零售商{male+female:,}人，其中女性{female:,}人。批发与进出口商合列，不能据此推断出口资格',
               place=CITIES[i][2],retailMale=male,retailFemale=female)
    for a in table('industry-us'):
        i=int(a['city'])
        for yy in ('14','19'):
            if not a['sites'+yy]:
                continue
            sites,workers=int(a['sites'+yy]),int(a['wage'+yy])
            survey(i,1900+int(yy),'US19',a['page'],'regional' if i==262 else 'city',
                   f'制造业场所{sites:,}处，年平均雇用工人{workers:,}人',
                   place=a['label'],establishments=sites,wageEarners=workers)
    for a in table('retail-us'):
        i=int(a['city'])
        n,own=int(a['stores29']),int(a['owners29'])
        survey(i,1929,'US29',a['page29'],'city',
               f'零售店{n:,}家，未列薪酬册的业主及商号成员{own:,}人',
               place=a['label'],stores=n,proprietorsAndMembers=own)
        if a['stores48']:
            n=int(a['stores48'])
            survey(i,1948,'US48',a['page48'],'regional',
                   f'{a["metro48"]}都会区零售店{n:,}家，范围大于市区',
                   place=a['metro48'],stores=n)
    for a in table('retail-ca'):
        i=int(a['city'])
        stores,male,female=map(int,(a['stores30'],a['male30'],a['female30']))
        survey(i,1930,'CA30',77,'city',
               f'零售店{stores:,}家，全职雇员{male+female:,}人，其中女性{female:,}人',
               place=a['place'],stores=stores,fullTimeMale=male,fullTimeFemale=female)
    # The 1919 volume gives direct foreign trade, not all inter-port trade.
    # Its ellipsis for exports is not an observation of zero.
    for a in table('customs-cn'):
        i=int(a['city'])
        inbound,total=int(a['imports']),int(a['total'])
        outbound=int(a['exports']) if a['exports']!='-' else None
        assert inbound+(outbound or 0)==total and a['populationScope'] in ('port','threePorts','adjacent'),a
        where=a['place']
        caveat='。土货出洋栏未列数' if outbound is None else ''
        if i==20:
            caveat+='，不并入满洲里及绥芬河分项'
        elif a['populationScope']=='adjacent':
            caveat+=f'。该口岸估计华民{int(a["population"]):,}人，不作全市人口'
        survey(i,1919,'CM19,CP19' if a['populationScope']=='adjacent' else 'CM19',59,
               'regional' if a['populationScope']=='adjacent' else 'customs',
               f'{where}直接对外货值{total:,}关平两，其中洋货进口{inbound:,}两'+caveat,
               place=a['port'],imports=inbound,exports=outbound,total=total,unit='关平两')
    # Individual line histories are not whole-city openings/closures.
    # Don't leak the known end date to the player at the initial opening.
    changes=defaultdict(set)
    for r in read('tram'):
        i=r['city']
        place,mode=r['name'],r['mode']
        source=references('TR'+str(r['rev']))
        for start,end in r['spans']:
            assert i in CITIES and 1800<=start<=2024 and (not end or start<=end<=2024)
            for period,action in ((start,'投入使用'),(end,'停用')):
                if period and (action,period,mode) not in changes[i]:
                    changes[i].add((action,period,mode))
                    marks[i].append(dict(when=key(str(period)),date=str(period),axis='tech',
                                         kinds=0,description=f'当地一段{mode}有轨线路{action}（分线路记录）',
                                         sources=source,type='t',locator=place+' / '+mode,
                                         series=dict(mode=mode,change=action)))
    for i,r in METRO.items():
        marks[i].append(dict(when=key(str(r['opened'])),date=str(r['opened']),axis='tech',
                             kinds=0,description='城市轨道交通系统开始服务（按地铁系统表口径，含试运营）',
                             sources='METRO',type='t'))
    for r in read('heritage'):
        marks[r['city']].append(dict(when=key(str(r['year'])),date=str(r['year']),axis='culture',
                                     kinds=0,description=f'附近的{r["title"]}列入世界遗产（名录编号{r["whc"]}，约{r["distanceKm"]}公里）',
                                     sources='WHC',type='c',whc=r['whc']))
    for i in CITIES:
        marks[i].sort(key=lambda x:(x['when'],x['description']))
    return marks


def observations():
    all_rows=defaultdict(list)
    def add(i,y,n,scale,source,locator):
        if n and y>=FIRST.get(i,0):
            all_rows[i].append(dict(year=y,value=n,scope=scale,source=source,locator=locator))
    for r in read('census-us'):
        add(r['city'],r['year'],r['persons'],'census','US'+str(r['table']),r['label']+' #'+str(r['rank']))
    for a in table('retail-ca'):
        add(int(a['city']),1931,int(a['population31']),'census','CA30','表16 p.77 '+a['place'])
    for a in table('customs-cn'):
        if a['populationScope']!='adjacent':
            add(int(a['city']),1919,int(a['population']),a['populationScope'],'CP19','口岸栏 p.114 '+a['place'])
    for i,s in FOOTPRINT.items():
        # Backcasts are supplementary. Keep low-plausibility estimates and
        # reconstructions of later planned towns out of live capacity.
        for y,n,_,_,_,confidence in s['epochs']:
            if y<1975 and confidence>=2 and i not in (4,91):
                add(i,y,n,'backcast','MTUC',f'UC_STATS {s["urbanId"]}_{y} 可信度{confidence}/3')
    for i,s in by_city('urban').items():
        if 'UN69' in s:
            page,place,*values=s['UN69']
            for y,n in zip((1920,1950),values):
                add(i,y,n,'metro','UN69',f'表46 p.{page} {place}')
        if 'F12' in s:
            code,name,v,note=s['F12']
            # 2020 is a projection in the 2018 edition.
            for y,n in zip(range(1950,2020,5),v):
                add(i,y,n,'metro','F12',f'#{code} {name}')
        if 'F21' in s and i!=29: # Macau–Zhuhai crosses a customs border
            code,name,v,note=s['F21']
            for y,n in enumerate(v,1975):
                add(i,y,n,'grid','F21',f'#{code} {name}')
    for i,s in by_city('places').items():
        for y,n in s.get('estimates',{}).items():
            add(i,int(y),n,'table','P'+str(i),f'地方人口表 {s["table"]}')
    for i in CITIES:
        # First prefer the latest reference year. Then official city reports,
        # gridded centres, older metro estimates, and finally secondary tables.
        rank={'census':0,'grid':1,'metro':2,'backcast':3,'port':4,'threePorts':4,'table':5}
        all_rows[i].sort(key=lambda r:(-r['year'],rank[r['scope']],r['source']))
    return all_rows


def pop(i,year,lookup=False):
    if year<FIRST.get(i,0):
        return None
    return next((r for r in POPULATION[i] if year-(20 if lookup else 0)<=r['year']<=year),None)


def result(axis,scope,period,sources,text,**extra):
    return dict(axis=axis,scope=scope,period=period,
                refs=references(sources).split(','),text=text,**extra)


def number(v):
    return (f'{v:,}' if isinstance(v,int) else f'{v:,.3f}'.rstrip('0').rstrip('.'))


def population_fact(r):
    return result('population',r['scope'],str(r['year']),r['source'],
                  f'{r["year"]}年{SCOPE_NAMES[r["scope"]]}约{number(r["value"])}人',
                  locator=r['locator'],value=r['value'],unit='人')


@lru_cache(maxsize=None)
def comparisons(iso,y):
    facts=[]
    for field,(axis,title,unit,code) in AGG.items():
        limit=9 if field in ('literacy','cityshare','school','population','primary','life','mpd') else (
            0 if field=='regimes' else 3)
        year=next((d for d in range(y-1,y-2-limit,-1) if field in MACRO.get((iso,d),{})),None)
        if year is None:
            continue
        if field=='population' and any(f['refs']==['MPD'] and f['axis']=='population' for f in facts):
            continue
        v=MACRO[iso,year][field]
        vtx=ROW[v] if field=='regimes' else number(v)
        desc=f'{year}年经济体{title}{vtx}{unit}'
        if field=='regimes':
            desc+='（学术编码）'
        facts.append(result(axis,'market',str(year),code,desc,
                            locator=iso+'/'+SERIES.get(field,field),value=v,unit=unit or '类别'))
    return facts


CONTEXT={'regional','market','terrain'}


def signal_text(row):
    scope=row['scope']
    prefix=(SCOPE_NAMES[scope]+' · ' if scope!='market' and
            not (row['axis']=='population' and scope not in CONTEXT) else '')
    return prefix+row['text']+' ['+','.join(row['refs'])+']'


def choose(rows,note=None):
    # Keep distinct local evidence and macro context visible in limited space.
    if not rows:
        return '本期未核得可靠记录'
    first=rows[0]
    selected=[first]
    additional=next((r for r in rows[1:] if (r['scope'] in CONTEXT)!=(first['scope'] in CONTEXT)),None)
    if not additional and len(rows)>1 and first['axis']!='population':
        additional=rows[1]
    if additional:
        selected.append(additional)
    text='。'.join(signal_text(r).rstrip('。') for r in selected)
    # The population label itself includes the year of the observation.
    if note and note!='年初只能参考此前观测':
        text+='（'+note+'）'
    return text


def regional_context():
    # Regional observations may illuminate surrounding conditions. They
    # convey neither city activity nor permission, even in planned capitals.
    by_place=defaultdict(list)
    for row in table('context'):
        ids,eu=region(row['scope'])
        assert not eu and ids and row['scope']!='*' and row['axis'] in AXES
        first,last=key(row['date']),key(row['until'])
        assert first<last and row['fact']
        fact=result(row['axis'],'regional',row['date'],row['sources'],
                    row['date']+' · '+row['fact'],area=row['scope'])
        for i in ids:
            by_place[i].append((first,last,fact))
    return by_place


REGIONAL=regional_context()


def zone_context(i,year):
    """Keep modern fixed outlines separate from dynamic footprint estimates.

    This is research context only and never enters conditions(), so overlap
    between multiple places in one polygon cannot create extra market demand.
    """
    zone=CENTRES.get(i)
    if not zone:
        return None
    epoch=next((e for e in reversed(zone['epochs']) if year-5<=e[0]<year),None)
    if not epoch:
        return None
    y,total,nres,gdp=epoch
    shared=len(zone['cities'])>1
    text=(str(y)+'年'+('多城共享统计区' if shared else '固定范围')+
          '回推，非住宅建筑覆盖约'+number(round(nres/1e6,2))+'平方公里')
    refs='UCDB,UCGRID'
    if gdp is not None:
        text+='，购买力平价产出估计约'+number(round(gdp/1e8,1))+'亿国际元'
        refs+=',UCGDP'
    return result('econ','outline',str(y),refs,text,
                  locator=f"UCDB #{zone['zone']} {zone['zoneLabel']}",
                  zone=zone['zone'],members=zone['cities'],builtM2=total,
                  nonResidentialM2=nres,gdpPPP=gdp)


CENTRES={i:z for z in read('centres') for i in z['cities']}


def slots(i,y):
    t=y*10000+101
    iso=CITIES[i][4]
    era=label(i,t)
    present=not era or era['category']=='town'
    base=identity(i,t,'name')
    market=identity(i,t,'market')
    out={k:[] for k in AXES}
    def add(r):
        out[r['axis']].append(r)
    if era:
        add(result('society','city' if present else 'terrain',era['first'],era['sources'],era['detail']))
    for r in IDENTITIES.get(i,[]):
        if r['start']<=t<r['end'] and r['market']==market:
            add(result('politics','regional',r['from'],r['sources'],'当期管治背景为'+market))
            break
    legal=evidence_at(i,t)
    accepted=[k for k,e in enumerate(legal) if e and e['status'] in ('C','A')]
    restriction=next((e for e in legal if e and e['status']=='X'),None)
    if not restriction and not accepted:
        restriction=next((e for e in legal if e and e['status']=='U'),None)
    if restriction:
        out['politics'].insert(0,result('politics','regional',day(restriction['start']),
                                           restriction['sources'],restriction['condition']))
    if present:
        # Business surveys are about specific activities in the sampled city only.
        b=BUSINESS.get(i,{})
        if y==2010 and 'DB10' in b:
            add(result('econ','city','2009','DB10,DB14',
                       f'世行本地商工公司案例约{b["steps"]}道程序、{b["days"]}天，成本占人均收入{b["costPct"]}%',
                       locator=f'DB10 PDF p.{b["DB10"]}',days=b['days'],steps=b['steps'],costPct=b['costPct']))
        if y==2010 and 'IAB10' in b:
            # The Philippine reference is Metro Manila. Quezon City is
            # distinct from the City of Manila in this directory.
            add(result('econ','regional' if i==69 else 'city','2009','IAB10,DB14',
                       f'外资制造子公司标准情境约{b["foreignDays"]}天，不代表分公司或合资',
                       locator=f'IAB10 PDF p.{b["IAB10"]}',days=b['foreignDays']))
        if i in PORTS and str(y-1) in PORTS[i]['thousandTEU']:
            b=PORTS[i]
            n=b['thousandTEU'][str(y-1)]
            add(result('econ','regional',str(y-1),'PORT',
                       f'{y-1}年{b["port"]}港区吞吐量{number(n)}千标准箱',locator='2024表 #'+str(b['row']),
                       value=n,unit='千标准箱'))
        observations=pop(i,y-1,True)
        if observations:
            add(population_fact(observations))
        if i in FOOTPRINT:
            f=FOOTPRINT[i]
            epoch=next((e for e in reversed(f['epochs']) if y-5<=e[0]<y and e[3]),None)
            if epoch:
                stamp,_,area,built,_,_=epoch
                add(result('society','grid',str(stamp),'MTUC',
                           f'{stamp}年连续城市网格范围{number(area)}平方公里，其中建筑覆盖约{number(built)}平方公里',
                           locator=f'UC_STATS {f["urbanId"]}_{stamp}',areaKm2=area,builtKm2=built))
        footprint=zone_context(i,y)
        if footprint:
            add(footprint)
        # Retain the latest item in each track and at most one additional item.
        seen=Counter()
        measures=set()
        for r in reversed(MARKS_BY_ID[i]):
            if r['when']>t or seen[r['axis']]>=2:
                continue
            if 'series' in r:
                if r['sources'] in measures:
                    continue
                measures.add(r['sources'])
            seen[r['axis']]+=1
            details={k:r[k] for k in ('series','locator','whc') if k in r}
            add(result(r['axis'],r.get('scope','site' if r.get('whc') else 'city'),
                       r['date'],r['sources'],r['date']+' · '+r['description'],**details))
        # Local chronology is valid social context; an economy-wide trend is not city evidence.
        if not out['society']:
            mark=next((r for r in reversed(MARKS_BY_ID[i]) if r['when']<=t and r['type'] in 'cteuip'),None)
            if mark:
                add(result('society','city',mark['date'],mark['sources'],
                           mark['date']+' · '+mark['description'],context='与当地生活有关的历史节点'))
    # In a planned city before construction, only geography and surrounding
    # economy are available. They must never be shown as urban statistics.
    local_events=[]
    for e in EVENTS:
        if e['when']>t or not covered(e['where'],i,e['when']):
            continue
        if e['scope']!='*':
            local_events.append(e)
    for axis in AXES:
        if axis=='population' or out[axis]:
            continue
        event=next((e for e in reversed(local_events) if e['axis']==axis),None)
        if event:
            add(result(axis,'regional',event['date'],event['sources'],
                       event['date']+' · '+event['fact']))
    if not out['politics'] and accepted:
        r=legal[accepted[0]]
        add(result('politics','regional',day(r['start']),r['sources'],r['form']+'。'+r['condition']))
    for first,last,fact in REGIONAL[i]:
        if first<=t<last:
            add(fact)
    for fact in comparisons(iso,y):
        add(fact)
    gaps={}
    for axis,rows in out.items():
        if not present:
            gaps[axis]='尚无可单列的本城市场'
        elif not rows:
            gaps[axis]='本期尚缺可核实记录'
        elif not any(r['scope'] not in CONTEXT for r in rows):
            gaps[axis]='仅有区域或经济体资料'
        elif axis=='population' and rows[0]['period']!=str(y):
            gaps[axis]='年初只能参考此前观测'
        elif all(y-int(f['period'][:4])>25 for f in rows if f['scope'] not in CONTEXT):
            gaps[axis]='本地材料距起点超过25年，仅记沿革'
    year_pop=[population_fact(r) for r in POPULATION[i] if r['year']==y] if present else []
    status=[('unsettled' if not present else 'restricted' if e and e['status']=='X' else
             'inapplicable' if y<ROUTES[k]['firstYear'] else 'unverified' if not e or e['status']=='U'
             else 'conditional' if e['status']=='C' else 'open') for k,e in enumerate(legal)]
    historical=status
    if EDITION[i]['stage']!='base':
        status=['reserved']*len(KINDS)
        accepted=[]
    return dict(schema=2,city=i,year=y,asOf=day(t)+'T08:00',name=base,market=market,
                **EDITION[i],historicalStatus=historical,
                geography=iso,customs=identity(i,t,'customs'),place=era['category'] if era else 'settlement',
                facts=out,gaps=gaps,retrospectivePopulation=year_pop,
                localRoutes=[KINDS[k] for k in accepted],status=status,
                evidence=[e['id'] if e else None for e in legal],
                eligibleMask=sum(1<<k for k in accepted))


METRO=by_city('metro')
PORTS=by_city('ports')
FOOTPRINT=by_city('footprint')
MACRO=records()
POPULATION=observations()
MARKS_BY_ID=towns()
def metrics_cpp():
    # Bound any tram effect by a documented line interval. Unknown closures
    # are chronology only. Full years strictly inside an interval avoid the
    # false precision of day/month on older calendar systems.
    tram_years=defaultdict(set)
    for row in read('tram'):
        for start,end in row['spans']:
            if end:
                tram_years[row['city']].update(range(start+1,end))
    readings=[]
    traces=[]
    for i,c in CITIES.items():
        previous=None
        for year in range(1920,2026):
            p=pop(i,year-1,True)
            persons=p['value'] if p else 0
            period=p['year'] if p else 0
            scope=SCOPE_NAMES[p['scope']] if p else ''
            reference=p['source'] if p else ''
            # The traffic bonus uses a measured preceding year only, never
            # presumed from a modern port label or lack of a smaller port.
            cargo=PORTS.get(i,{}).get('thousandTEU',{}).get(str(year-1),0)
            shipping=5 if cargo>10000 else (3 if cargo else 0)
            recent=MACRO.get((c[4],year-1),{})
            internet=int(recent.get('IT.NET.USER.ZS',-1))
            school=int(recent.get('SE.SEC.ENRR',-1))
            mobile=int(recent.get('IT.CEL.SETS.P2',-1))
            transport=shipping+(4 if METRO.get(i,{}).get('opened',9999)<year else 0)
            transport+=2 if year in tram_years[i] else 0
            item=(persons,period,transport,internet,school,mobile,scope,reference)
            if item!=previous:
                readings.append(init(i,year,*item))
                previous=item
        for r in MARKS_BY_ID[i]:
            traces.append(init(i,r['when'],r['kinds'],r['date'],AXES[r['axis']],r['description'],r['sources']))
    steps=[init(i,r.get('days',0),r.get('foreignDays',0),r.get('steps',0),r.get('DB10',0),r.get('IAB10',0))
           for i,r in sorted(BUSINESS.items())]
    local=[init(a['city'],a['start'],a['days'],a['source']) for a in
           sorted(MUNICIPAL,key=lambda item:-item['start'])]
    return inc([array('Reading','readings',readings),array('Mark','marks',traces),
                array('Benchmark','samples',steps),array('Municipal','localSamples',local)])


def source_codes(r):
    ids={'P'+str(r['city']),*r['money']['refs']}
    for facts in r['facts'].values():
        for f in facts:
            ids.update(f['refs'])
    return sorted(ids)


def snapshots_cpp(rows):
    sources=[init(k,v['grade'],v['title'],v['locator'],v['url']) for k,v in sorted(SOURCES.items())]
    records=[]
    for r in rows:
        fields=[choose(r['facts'][axis],r['gaps'].get(axis)) for axis in AXES]
        records.append('{'+str(r['year'])+','+str(r['eligibleMask'])+','+init(*fields)+
                       ',"'+','.join(source_codes(r))+'"}')
    return inc([array('Source','bibliography',sources),array('Dossier','snapshots',records)])
