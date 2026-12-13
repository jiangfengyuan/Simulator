"""Human reading edition of the versioned data. All renderers are offline."""
from collections import Counter, defaultdict

from chronicle_model import (ACTIONS, AXES, CITIES, EDITION, EVENTS, IDENTITIES, KINDS, LABELS, NAMES, ROUTES,
                             RULES, SOURCES, UNBOUNDED, YEARS, covered, day)
from chronicle_facts import MARKS_BY_ID, SCOPE_NAMES
from chronicle_routes import unpack, union_mask

GRADES={'P':'原始文献或官方资料','S':'二手史料','D':'统计和估计'}
RULE_INDEX={a['id']:a for a in RULES}
STATES={'unverified':'资料待核','inapplicable':'技术窗口未到','restricted':'历史受限',
        'unsettled':'尚未形成','conditional':'有条件','open':'可办理'}
LOCAL={'city','table','census'}
WIDER={'grid','metro','site','backcast','outline','port','threePorts','customs'}


def scope(rows):
    if any(r['scope'] in LOCAL for r in rows):
        return 'local'
    if any(r['scope'] in WIDER for r in rows):
        return 'wider'
    return 'context' if rows else 'missing'


def quality(rows):
    for r in rows:
        yield dict(city=r['city'],year=r['year'],
                   scope={k:scope(r['facts'][k]) for k in AXES},
                   counts={k:len(r['facts'][k]) for k in AXES},notes=r['gaps'])


def safe(s):
    return str(s).replace('|','&#124;').replace('\n',' ').replace('<','&lt;').replace('>','&gt;')


def refs(names,ids=None):
    if isinstance(names,str):
        names=names.split(',')
    if ids is not None:
        ids.update(names)
    return ' '.join('['+k+']('+safe(SOURCES[k]['url']).replace('(','%28').replace(')','%29')+')' for k in names)


def foot(names,ids):
    if isinstance(names,str):
        names=names.split(',')
    ids.update(names)
    return ' '.join('['+k+']['+k+']' for k in names)


def format_fact(f,ids):
    s=f['text']
    if f.get('locator') and f['scope']!='market':
        s+='（'+f['locator']+'）'
    if 'whc' in f:
        s+=f' [名录](https://whc.unesco.org/en/list/{f["whc"]}/)'
    return safe(s)+' '+foot(f['refs'],ids)


def location(rows,ids):
    if not rows:
        return '—'
    # Keep dated local events alongside measured values. Where both a
    # regional institutional fact and a statistical series exist, show both.
    selected=rows[:1]
    second=next((r for r in rows[1:] if r['scope'] in LOCAL),None) if rows[0]['scope'] in WIDER else None
    if not second:
        second=next((r for r in rows[1:] if (r['scope']=='market')!=(rows[0]['scope']=='market')),None)
    if second or len(rows)>1:
        selected.append(second or rows[1])
    fields=[]
    for item in selected:
        label=SCOPE_NAMES[item['scope']]
        prefix=(label+' · ' if item['scope'] not in ('city','market')
                and item['axis']!='population' else '')
        fields.append(prefix+format_fact(item,ids))
    return '<br>'.join(fields)


def topic_names(keys,starter=True):
    routes=[ROUTES[KINDS.index(k)] for k in keys]
    return '、'.join((r['starter']+'（'+r['business']+'的前置服务）'
                     if starter and r['starter'] else r['business']) for r in routes)


def rule_detail(code,ids):
    r=RULE_INDEX[code]
    return (f"**{safe(r['form'])}**　{safe(r['condition'])} "+foot(r['sources'],ids)+
            f" [规则](../POLICY.md#{code})")


def local_decisions(row,ids):
    if row['stage']!='base':
        return [f"**{row['selection']}。** 此版本保留档案，暂不提供开业、设点、贸易或投资入口。"
                "本条说明游戏范围。各业在当年的制度条件另见数据包 historicalStatus 和下方准入依据。"]
    by_rule=defaultdict(list)
    fallback=defaultdict(list)
    for k,status,code in zip(KINDS,row['status'],row['evidence']):
        (by_rule if code else fallback)[code or status].append(k)
    if row['place'] not in ('town','settlement'):
        return ['**无本地开业入口。** '+safe(row['facts']['society'][0]['text'])]
    lines=[]
    if not row['localRoutes']:
        lines.append('**无本地开业入口。** 仍可查阅当期背景和依据。')
    for code,keys in by_rule.items():
        r=RULE_INDEX[code]
        status={'A':'可办理','C':'有条件','X':'历史受限','U':'资料待核'}[r['status']]
        title='全部路线' if len(keys)==len(KINDS) else topic_names(keys)
        lines.append(f"- {status} · {title}　"+rule_detail(code,ids))
    if 'inapplicable' in fallback:
        lines.append('- 技术窗口未到 · '+topic_names(fallback['inapplicable'])+'。')
    if 'unverified' in fallback:
        lines.append(f"- 资料待核 · {len(fallback['unverified'])} 条路线缺少可适用的开业依据。"
                     +topic_names(fallback['unverified'])+'。')
    entries=row['entryPartners']
    if entries:
        by_direction=defaultdict(list)
        for k,partners in entries.items():
            label='进货' if k=='retail' else ('出口' if k in ('factory','wholesale','farm','mine','freight') else '交付服务')
            by_direction[(label,tuple(partners))].append(k)
        for (label,partners),keys in by_direction.items():
            labels='、'.join(CITIES[j][1] for j in partners[:4])
            count=len(partners)
            suffix=f'等 {count} 个地点' if count>4 else ''
            lines.append(f'- 跨境{label} · {topic_names(keys)}　按今名索引可核至{labels}{suffix}。')
    else:
        lines.append('- 该起点没有同时满足本地开业、定向交易和贸易结算的跨境组合。')
    return lines


def window(begin,end):
    return (day(begin)+' 起') if end==UNBOUNDED else (day(begin)+' 至 '+day(end)+' 前')


def dossier(records):
    i=records[0]['city']
    city=CITIES[i]
    ids={'P'+str(i)}
    lines=[f'# {i:03d}　{city[1]} · {city[2]}','',
           '[返回城市索引](../CITIES.md) · [六个起点与推演方法](../README.md) · [规则原表](../POLICY.md)','',
           '[版本范围](../EDITION.md)　'+('首期 · ' if EDITION[i]['stage']=='base' else '')+EDITION[i]['selection'],'',
           f'名录定位采用今名和地区码 {city[4]}。同名地点以编号为准。'
           '表中采用每年元旦 08:00 以前已结束的统计期，发布日期可能更晚，属于历史回推。'
           '下方年表供研究查阅，游戏只显示已生效或已公开的节点。','',
           '| 起点 | 当时名称 | 市场背景 | 可选本地路线 | 可选跨境伙伴数 |',
           '|---|---|---|---:|---:|']
    for r in records:
        lines.append(f"| [{r['year']}](#y{r['year']}) | {r['name']} | {r['market']} | "
                     f"{len(r['localRoutes'])} | {bin(union_mask(r)).count('1')} |")
    for r in records:
        y=r['year']
        money=r['money']
        currency=money['book']
        if money['cash']!=currency:
            currency+=' 记账，现金为 '+money['cash']
        if money['basis']=='gap':
            currency+='，未核实币种，模型仅使用内部计价单位'
        elif money['rateMode']=='model':
            currency+='，汇价由模型估计'
        lines+=['',f'<a id="y{y}"></a>','',f"## {y} 年 · {r['name']}",'',
                ('计价参考　'+currency+' '+foot(money['refs'],ids) if r['place'] in ('town','settlement')
                 else '尚未形成可单列的城市市场，不提供本地开业。'),'',
                '| 维度 | 当地或邻近空间证据 | 区域与经济体背景 | 资料边界 |',
                '|---|---|---|---|']
        for k,title in AXES.items():
            facts=r['facts'][k]
            local=[f for f in facts if f['scope'] in LOCAL|WIDER]
            regional=[f for f in facts if f not in local]
            if k=='econ':
                regional.sort(key=lambda f: f['scope']=='market' and f['refs']==['MPD'])
            cells=[title,location(local,ids),location(regional,ids),r['gaps'].get(k,'—')]
            lines.append('| '+' | '.join(cells)+' |')
        if r['retrospectivePopulation']:
            lines+=['','事后对照（同年，不带入元旦）　'+'。'.join(
                format_fact(f,ids) for f in r['retrospectivePopulation'])+'。不同边界不能相加。']
        lines+=['']+local_decisions(r,ids)
    lines+=['','## 按地点查证','',
            '城市记录按原资料时间精度列出。带有行业标记的事件参与本地条件计算，未标记者仅供查阅。'
            '区域冲击与准入规则分列，不从某家企业的存在推断所有行业均可经营。','',
            '| 资料期 | 类别 | 事实 | 行业关联 | 引用 |','|---|---|---|---|---|']
    for m in MARKS_BY_ID[i]:
        kinds=[KINDS[k-1] for k in unpack(m['kinds'])]
        lines.append(f"| {m['date']} | {AXES[m['axis']]} | {safe(m['description'])} | "
                     f"{topic_names(kinds) if kinds else '—'} | {foot(m['sources'],ids)} |")
    if i in LABELS or i in IDENTITIES:
        lines+=['','### 名称与适用边界','']
        for r in LABELS.get(i,[])+IDENTITIES.get(i,[]):
            details=(r['label']+'　'+r['detail']) if 'label' in r else ' · '.join(
                filter(None,[r['name'],r['market'],r['customs']]))
            lines.append(f"- {window(r['start'],r['end'])}　{details} "+foot(r['sources'],ids))
    lines+=['','### 影响这里的外部事件','',
            '所列影响是设计假设。冲击的长度不代表法律存续期。各期的行业、强度和归档身份见[事件数据](../../../data/chronicle/v2/events.jsonl)。','',
            '| 资料期 | 历史事实 | 游戏处理 | 引用 |','|---|---|---|---|']
    for e in EVENTS:
        if covered(e['where'],i,e['when']):
            lines.append(f"| {e['date']} | {safe(e['fact'])} | {safe(e['effect'])} | {foot(e['sources'],ids)} |")
    lines+=['','## 取证索引','',
            '〔原〕为原始文献或官方资料，〔统〕为统计或模型估计，〔二〕为二手史料。'
            '点击编号进入来源。完整变量和复核说明见[资料表](../SOURCES.md)。','']
    for code in sorted(ids):
        entry=SOURCES[code]
        grade={'P':'原','S':'二','D':'统'}[entry['grade']]
        lines.append(f"- [{code}][{code}] 〔{grade}〕{safe(entry['title'])} · {safe(entry['locator'])}")
    lines+=['']+[f"[{code}]: <{SOURCES[code]['url']}>" for code in sorted(ids)]
    return '\n'.join(lines)+'\n'
def editions(rows):
    groups=defaultdict(list)
    for i,d in sorted(EDITION.items()):
        groups[d['stage'],d['selection']].append(i)
    counts=Counter(d['stage'] for d in EDITION.values())
    lines=['# 首期地点与扩展预留','',
           '[城市索引](CITIES.md) · [开局核验](COVERAGE.md) · [研究说明](README.md)','',
           f"原名录保留 {len(CITIES)} 个稳定编号。首期收录 {counts['base']} 个，"
           f"《中国市场DLC》预留 {counts['china']} 个，其他地区预留 {counts['region']} 个。"
           "后续地区的名称、分组和发行时间均未定。预留地点只能查档，新世界不创建当地市场主体。",'',
           '中国按本期指定范围与现今区位筛选，省会包括自治区首府，厦门单列。'
           '海外按首都和行政中心、主要区域中心、重要工业港口及知名城市综合取舍，'
           '山景城和库比蒂诺单列。小型城镇或同一都市圈的次级节点有一部分暂缓。'
           '这是游戏选址取舍，分组只列一个主要理由，不代表人口排名或任何时代的行政归属。','',
           '版本筛选独立于制度判定。首期地点仍须有当时当地适用的经营依据。'
           '研究数据保留全部候选地点的六个起点，版本名单不随游戏日期自动解锁。','']
    continents=['亚洲','欧洲','北美洲','南美洲','非洲','大洋洲']
    places=defaultdict(list)
    for i,c in CITIES.items():
        if EDITION[i]['stage']=='base':
            places[(c[7],c[4])].append(i)
    open_years={(r['city'],r['year']) for r in rows if r['stage']=='base' and r['localRoutes']}
    def listed(ids):
        return '、'.join(f'[{i:03} {CITIES[i][1]}](cities/{i:03}.md)' for i in ids)
    def totals(label,groups):
        ids=[i for g in groups for i in g]
        return f'| {label} | {len(groups)} | {len(ids)} | '+ ' | '.join(
            str(sum((i,y) in open_years for i in ids)) for y in YEARS)+' |'
    lines+=['## 首发地图','',
            '开局地图默认列出首发地点。「只看可选」会按当时的创业方式和行业过滤。'
            '「预留档案」可单独查阅暂缓地点，点名搜索也能找到。','',
            '下表按游戏的「同一地区」筛选代码计数，保留名录分组名称。年份栏统计当年元旦至少能申请一种本地经营路线的地点。'
            '路线可能附带规模、行业或许可条件，跨境还须核对方向与交易种类。'
            '未开放的地点可能是当时受限、尚未形成或缺少足够证据。','',
            '| 地图分区 | 国家和地区条目 | 首发地点 | '+' | '.join(map(str,YEARS))+' |',
            '|---|---:|---:|'+'---:|'*len(YEARS)]
    for a,area in enumerate(continents):
        lines.append(totals(f'[{area}](#area{a})',[v for (n,_),v in places.items() if n==a]))
    lines+=[totals('合计',list(places.values())),'',
            '[查看预留地点](#reserved) · [按城市查看各年开业路线数](CITIES.md)','']
    for a,area in enumerate(continents):
        lines+=[f'<a id="area{a}"></a>',f'## {area}','',
                '| 国家或地区 | 地点数 | 点名称查阅六个起点 |','|---|---:|---|']
        for (n,iso),ids in places.items():
            if n==a:
                lines.append(f'| {CITIES[ids[0]][3]} · {iso} | {len(ids)} | {listed(ids)} |')
        lines.append('')
    lines+=['<a id="reserved"></a>','## 预留档案','']
    for stage,name in [('china','中国预留'),('region','其他地区预留')]:
        lines+=[f'### {name} · {counts[stage]} 个地点','']
        for (tag,why),ids in groups.items():
            if stage==tag:
                lines+=[f'**{why}（{len(ids)}）**','',listed(ids)+'。','']
    return '\n'.join(lines)


def catalogue(rows,counts):
    lines=['# 城市研究索引','',
           '[阅读说明](README.md) · [引文](SOURCES.md) · [经营条件](POLICY.md) · [核验清单](COVERAGE.md)','',
           '地点按名录编号排列。数字是本版本当年元旦可选的本地路线数，每城共核 24 条。'
           '零表示没有入口。点进城市可区分未形成、资料待核和制度受限。另见[版本名单](EDITION.md)。','',
           '| 编号 | 名录地点 | 地区索引 | '+' | '.join(map(str,YEARS))+' |',
           '|---:|---|---|'+'---:|'*len(YEARS)]
    for i,c in CITIES.items():
        values=rows[(i-1)*len(YEARS):i*len(YEARS)]
        links=[f"[{len(r['localRoutes']) if r['stage']=='base' else '预留'}](cities/{i:03}.md#y{r['year']})" for r in values]
        lines.append(f"| {i:03} | [{c[1]} · {safe(c[2])}](cities/{i:03}.md) | {c[3]} | "+
                     ' | '.join(links)+' |')
    return '\n'.join(lines)+'\n'


def bibliography():
    lines=['# 来源与定位','',
           '点编号回到文献。原始法令、政府网页与政府机构回顾均归原始或官方一类，仍须按定位说明判断用途。'
           '城市条目为固定修订的二手索引。引文多不相互独立，不能按条数决定可信度。'
           '统计估计的误差、使用条件及数据授权见[编制说明](README.md)。','']
    for grade in ('P','D','S'):
        lines+=['## '+GRADES[grade],'','| 编号 | 题名或资料提供者 | 段落、页码与口径 |','|---|---|---|']
        for k,r in sorted(SOURCES.items()):
            if r['grade']==grade:
                lines.append('| '+refs(k)+' | '+safe(r['title'])+' | '+safe(r['locator'])+' |')
        lines+=['']
    return '\n'.join(lines)


def rules_document():
    lines=['# 开业和跨境规则目录','',
           '日期表示模型实际查表区间，右端不含。原始年、月、日和来源在[规则文件](../../data/chronicle/v2/rules.jsonl)。'
           '同一动作如有明示限制优先限制，其余按表中第一条适用记录取值。'
           '样本研究的有效窗口届满只阻止用同一证据批准新申请，不消灭已有企业。','',
           '起点设定为具备相应当地资格的经营者。跨境方向为来源地到目标地，零售进货按供应商到商店查货物和结算。'
           '星号表示不限来源，数字为地点编号，双字母为名录地区索引，EU 依加入时间计算。'
           '本地开业另要求来源和目标为同一地点。','']
    for r in RULES:
        kinds=[KINDS[j-1] for j in unpack(r['kinds'])]
        ops='、'.join(NAMES[j-1] for j in unpack(r['ops']))
        routes='全部路线' if len(kinds)==len(KINDS) else topic_names(kinds,starter=r['ops']==1)
        origin=r.get('origin','*')
        target=r.get('target') or ','.join(map(str,sorted(r['dst'][0])))
        result={'X':'历史受限','U':'资料待核','C':'有条件','A':'可办理'}[r['status']]
        lines +=[f"<a id=\"{r['id']}\"></a>",'',f"### {r['form']} · {r['id']}",'',
                 f"{window(r['start'],r['end'])}　{origin} → {target}　{result}",'',
                 f'{ops}　{routes}','',safe(r['condition'])+' '+refs(r['sources']),'']
    return '\n'.join(lines)


def report(rows,counts):
    lines=['# 证据覆盖与缺口','',
           '每个地点有六个起点，每个起点核对六个维度。表内优先按最接近地点的证据分一类。'
           '有市级记录不表示有同年调查，可能只有较早沿革。人文与商业事件为离散记录，人口口径单独标识。'
           '数据包中的 coverage.jsonl 提供每一格的范围、条数和缺项。','',
           '| 起点 | 首期可开业的地点 | 首期本地路线组合 | 首期至少一条路线可直接开局的有向地点对 | 全名录六维缺项数 |',
           '|---|---:|---:|---:|---:|']
    bad=0
    for y in YEARS:
        year=[r for r in rows if r['year']==y]
        n=sum(not facts for r in year for facts in r['facts'].values())
        bad+=n
        lines.append(f"| {y} | {sum(bool(r['eligibleMask']) for r in year)} | "
                     f"{sum(len(r['localRoutes']) for r in year)} | {counts[y]:,} | {n} |")
    totals=Counter(scope(facts) for r in rows for facts in r['facts'].values())
    old=sum('超过25年' in note for r in rows for note in r['gaps'].values())
    absent=sum(r['place'] not in ('settlement','town') for r in rows)
    lines+=['',f"合计 {len(rows)*len(AXES):,} 格，有当地记录的 {totals['local']:,} 格，"
            f"最细到网格、都会区、口岸或近邻的 {totals['wider']:,} 格，只有选址地区、区域或经济体背景的 {totals['context']:,} 格。"
            f"按时间另查，有 {old:,} 格的本地或近邻资料距起点超过 25 年。"
            f"尚未形成可单列市场的有 {absent} 个地点与年份组合。",'',
            f'共有 {bad:,} 格缺少任何适用记录。'
            '已核验的空值保留为空，不等同于历史活动为零。未成城时期只列周边背景。','',
            '| 年份 | 维度 | 市域或当地 | 网格、都会区或邻近 | 仅选址地、区域或经济体 | 资料缺口 |',
            '|---|---|---:|---:|---:|---:|']
    for y in YEARS:
        for k,desc in AXES.items():
            c=Counter(scope(r['facts'][k]) for r in rows if r['year']==y)
            lines.append(f"| {y} | {desc} | {c['local']} | {c['wider']} | {c['context']} | {c['missing']} |")
    lines+=['','## 尚缺的资料','',
            '下列链接直接定位到该城该年。制度和统计边界不同的地点并未使用邻城补齐。','']
    for y in YEARS:
        for k,desc in AXES.items():
            gaps=[f"[{CITIES[r['city']][1]}](cities/{r['city']:03d}.md#y{y})"
                  for r in rows if r['year']==y and not r['facts'][k]]
            if gaps:
                lines.append(f"- {y} 年 · {desc}（{len(gaps)}）　"+'、'.join(gaps))
    if not bad:
        lines.append('各格均有背景记录。仍须区分地区材料与本地调查。')
    return '\n'.join(lines)+'\n'
