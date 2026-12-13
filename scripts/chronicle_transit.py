"""Re-import reviewed local tramway records from the cited revisions (lxml).

Run with the directory containing tram-<key>.html.gz as the argument.
The release build uses the resulting small table, never the source HTML.
"""
import re
import sys
import unicodedata

from collections import defaultdict
from pathlib import Path
from chronicle_import import DATA, cities, jsonfile
from chronicle_places import document, norm


def matrix(t):
    ongoing={}
    for row in t.xpath('./tbody/tr|./tr'):
        pos=0
        cells={x:a[1] for x,a in ongoing.items()}
        ongoing={x:(n-1,v) for x,(n,v) in ongoing.items() if n>1}
        for c in row.xpath('td|th'):
            while pos in cells:
                pos+=1
            w=int(c.get('colspan','1'))
            h=int(c.get('rowspan','1'))
            for _ in range(w):
                cells[pos]=norm(c)
                if h>1:
                    ongoing[pos]=(h-1,norm(c))
                pos+=1
        if cells:
            yield [cells.get(x,'') for x in range(max(cells)+1)]


def inventory(doc):
    for node in doc.xpath('//br'):
        node.tail=' / '+(node.tail or '')
    for t in doc.xpath('//table[contains(@class, "wikitable")]'):
        it=matrix(t)
        h=[re.sub('[^a-zA-Z]','',c).lower() for c in next(it,[])]
        h=['datefrom' if x.startswith('datefrom') else x for x in h]
        if 'location' not in h or 'datefrom' not in h:
            continue
        name=h.index('location')
        kind=h.index('tractiontype')
        start=h.index('datefrom')
        for row in it:
            if len(row)<=start+1 or not row[name]:
                continue
            yield (row[name],row[kind],row[start],row[start+1])


def tidy(name):
    name=unicodedata.normalize('NFKD',name)
    return re.sub('[^a-z]','',name.lower())


# Same-spelled cities in other countries, and tables duplicated by redirects.
REJECT={'Canada':(142,318,393),'Central_America':(286,),'Chile':(281,),
        'North_America':(333,),'asia':(140,141,348),'south':(55,),
        'the_Netherlands':(230,),'the_United_Kingdom':(306,396),
        'ocean':(289,),'Brazil':(29,)}
ALIAS={'europe':{4:139,5:139,6:139,41:169,42:169,43:169,47:172},
       'asia':{46:28,66:120,74:126,101:128,104:56,105:56,
               126:135,127:135,128:134,129:134},
       'africa':{1:356,2:356,3:356,11:357,12:357,13:357,20:351,21:351,25:350,
                 64:361,65:361},
       'Croatia':{7:218,8:218},'Brazil':{96:322,97:322,98:322,99:322},
       'North_America':{10:316,11:316}}
TRACTION={'horse':'马拉','horsecar':'马拉','cable':'缆索','mule':'骡拉',
          'steam':'蒸汽','steam/narrow gauge':'蒸汽','electric (overhead wire)':'电力','electric':'电力','electric / (600 v dc)':'电力',
          'electric. light rail/tram-train':'电力','animal':'畜力','human':'人力',
          'petrol (gasoline)':'汽油','petrol':'汽油','diesel':'柴油','gas':'燃气',
          'accumulator (storage battery)':'蓄电池','compressed air':'压缩空气'}


def intervals(start,end):
    # Use year precision consistently. Some line dates use old calendars.
    # Do not turn an unspecified closure into an endless present-day line.
    def years(s):
        if '?' in s or re.search(r'\d{4}s|c(?:a)?\.|\bby\b|approx|plans?|proposed|never',s,re.I):
            return []
        return [int(y) for y in re.findall(r'\b(?:18|19|20)\d{2}\b',s)]
    a,b=years(start),years(end)
    if len(a)>1 and len(a)!=len(b):
        return []
    if len(a)!=len(b):
        b=[None]*len(a)
    output=[]
    for lo,hi in zip(a,b):
        if lo>2024 or (hi and hi<lo):
            continue
        output.append([lo,hi if hi and hi<=2024 else None])
    return output


def matches(path):
    labels=[]
    by_name=defaultdict(list)
    for c in cities():
        by_name[tidy(c[2])].append(c[0])
    for p in sorted(path.glob('tram-*.html.gz')):
        doc,rev=document(p)
        tag=p.name[5:-8]
        if tag in ('Turkey','world','India'):
            continue
        for row,(name,mode,start,end) in enumerate(inventory(doc),1):
            if name.startswith(('♦','→')) and tag!='Croatia':
                continue
            clean=re.split(r'[(/]|, (?:modern|now)| – ',name)[0].strip()
            direct=ALIAS.get(tag,{}).get(row)
            for i in ([direct] if direct else by_name.get(tidy(clean),[])):
                if i in REJECT.get(tag,()):
                    continue
                traction=TRACTION.get(mode.lower())
                if not traction:
                    continue
                spans=intervals(start,end)
                if not spans:
                    continue
                labels.append(dict(city=i,chapter=tag,rev=rev,line=row,name=name,
                                   mode=traction,spans=spans))
    return sorted(labels,key=lambda r:(r['city'],r['chapter'],r['line']))

if __name__=='__main__':
    rows=matches(Path(sys.argv[1]))
    assert len(rows)>280
    jsonfile(DATA/'tram.jsonl',rows)
