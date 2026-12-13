"""Rebuild the offline gazetteer with the original GeoNames archive. No network at build time."""
import argparse
import collections
import hashlib
import json
import re
import unicodedata
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'World_Cities_Directory.md'
DESTINATION = ROOT / 'src/world/cities.inc'
MARKETS = dict(item.split('=') for item in """
中国内地=CN:CNY 中国香港=HK:HKD 中国澳门=MO:MOP 中国台湾=TW:TWD 日本=JP:JPY 韩国=KR:KRW
朝鲜=KP:KPW 蒙古=MN:MNT 新加坡=SG:SGD 马来西亚=MY:MYR 泰国=TH:THB 越南=VN:VND
印度尼西亚=ID:IDR 菲律宾=PH:PHP 缅甸=MM:MMK 柬埔寨=KH:KHR 老挝=LA:LAK 文莱=BN:BND
东帝汶=TL:USD 印度=IN:INR 巴基斯坦=PK:PKR 孟加拉国=BD:BDT 斯里兰卡=LK:LKR 尼泊尔=NP:NPR
不丹=BT:BTN 马尔代夫=MV:MVR 阿富汗=AF:AFN 阿联酋=AE:AED 沙特阿拉伯=SA:SAR 卡塔尔=QA:QAR
科威特=KW:KWD 巴林=BH:BHD 阿曼=OM:OMR 土耳其=TR:TRY 伊朗=IR:IRR 伊拉克=IQ:IQD
以色列及巴勒斯坦地区=IL:ILS 黎巴嫩=LB:LBP 约旦=JO:JOD 叙利亚=SY:SYP 也门=YE:YER 哈萨克斯坦=KZ:KZT
乌兹别克斯坦=UZ:UZS 吉尔吉斯斯坦=KG:KGS 塔吉克斯坦=TJ:TJS 土库曼斯坦=TM:TMT 阿塞拜疆=AZ:AZN 格鲁吉亚=GE:GEL
亚美尼亚=AM:AMD 英国=GB:GBP 法国=FR:EUR 荷兰=NL:EUR 比利时=BE:EUR 卢森堡=LU:EUR
爱尔兰=IE:EUR 摩纳哥=MC:EUR 德国=DE:EUR 瑞士=CH:CHF 奥地利=AT:EUR 捷克=CZ:CZK
波兰=PL:PLN 匈牙利=HU:HUF 斯洛伐克=SK:EUR 意大利=IT:EUR 西班牙=ES:EUR 葡萄牙=PT:EUR
希腊=GR:EUR 克罗地亚=HR:EUR 塞尔维亚=RS:RSD 斯洛文尼亚=SI:EUR 波斯尼亚和黑塞哥维那=BA:BAM 阿尔巴尼亚=AL:ALL
黑山=ME:EUR 马耳他=MT:EUR 瑞典=SE:SEK 挪威=NO:NOK 丹麦=DK:DKK 芬兰=FI:EUR
冰岛=IS:ISK 爱沙尼亚=EE:EUR 拉脱维亚=LV:EUR 立陶宛=LT:EUR 俄罗斯=RU:RUB 乌克兰=UA:UAH
白俄罗斯=BY:BYN 罗马尼亚=RO:RON 保加利亚=BG:BGN 摩尔多瓦=MD:MDL 美国=US:USD 加拿大=CA:CAD
墨西哥=MX:MXN 巴拿马=PA:PAB 哥斯达黎加=CR:CRC 危地马拉=GT:GTQ 古巴=CU:CUP 多米尼加共和国=DO:DOP
牙买加=JM:JMD 巴哈马=BS:BSD 萨尔瓦多=SV:USD 巴西=BR:BRL 阿根廷=AR:ARS 智利=CL:CLP
哥伦比亚=CO:COP 秘鲁=PE:PEN 委内瑞拉=VE:VES 厄瓜多尔=EC:USD 乌拉圭=UY:UYU 巴拉圭=PY:PYG
玻利维亚=BO:BOB 圭亚那=GY:GYD 苏里南=SR:SRD 埃及=EG:EGP 摩洛哥=MA:MAD 阿尔及利亚=DZ:DZD
突尼斯=TN:TND 利比亚=LY:LYD 苏丹=SD:SDG 尼日利亚=NG:NGN 加纳=GH:GHS 塞内加尔=SN:XOF
科特迪瓦=CI:XOF 肯尼亚=KE:KES 埃塞俄比亚=ET:ETB 坦桑尼亚=TZ:TZS 乌干达=UG:UGX 卢旺达=RW:RWF
刚果民主共和国=CD:CDF 刚果共和国=CG:XAF 喀麦隆=CM:XAF 南非=ZA:ZAR 安哥拉=AO:AOA 莫桑比克=MZ:MZN
津巴布韦=ZW:ZWL 赞比亚=ZM:ZMW 纳米比亚=NA:NAD 博茨瓦纳=BW:BWP 毛里求斯=MU:MUR 马达加斯加=MG:MGA
澳大利亚=AU:AUD 新西兰=NZ:NZD 斐济=FJ:FJD 巴布亚新几内亚=PG:PGK 萨摩亚=WS:WST
""".split())
SUPPLEMENT = """
石家庄 Shijiazhuang 中国内地
太原 Taiyuan 中国内地
呼和浩特 Hohhot 中国内地
长春 Changchun 中国内地
南昌 Nanchang 中国内地
南宁 Nanning 中国内地
海口 Haikou 中国内地
贵阳 Guiyang 中国内地
拉萨 Lhasa 中国内地
兰州 Lanzhou 中国内地
西宁 Xining 中国内地
银川 Yinchuan 中国内地
乌鲁木齐 Urumqi 中国内地
山景城 Mountain_View 美国
库比蒂诺 Cupertino 美国
布隆方丹 Bloemfontein 南非
"""
# Only append new ids. Guard same-name localities against changes in the population ranking.
PINNED = {12: 1886760, 24: 1810821, 261: 5101798, 275: 4509177, 277: 4393217,
          289: 5746545, 406: 6204696, 424: 5375480}


def normalize(value):
    return re.sub('[^a-z0-9]', '', unicodedata.normalize('NFKD', value).lower())


def directory():
    main = SOURCE.read_text(encoding='utf-8').split('## 第二部分：')[1].split('## 第三部分：')[0]
    items = []
    for line in main.splitlines():
        if re.match(r'^\| \d+ \|', line):
            n, zh, en, region, traits = (s.strip() for s in line.split('|')[1:-1])
            if int(n) != len(items)+1:
                raise ValueError('non-contiguous source rows')
            items.append((zh, en, region.partition('（')[0], '' if traits == '—' else traits))
    assert len(items) == 410
    for line in SUPPLEMENT.strip().splitlines():
        zh, en, region = line.split()
        items.append((zh, en.replace('_', ' '), region, ''))
    assert len(items) == 426
    return items


def matches(data):
    index = collections.defaultdict(list)
    with zipfile.ZipFile(data) as archive:
        name, = [s for s in archive.namelist() if s.endswith('.txt')]
        for line in archive.read(name).decode('utf-8').splitlines():
            row = line.split('\t')
            country = row[8]
            for word in {normalize(a) for a in [row[1], row[2]] + row[3].split(',')} - {''}:
                index[country, word].append(row)
    return index


def generate(path, audit):
    index = matches(path)
    rows, used, missing = [], set(), []
    for i, (zh, en, region, traits) in enumerate(directory(), 1):
        iso, ccy = MARKETS[region].split(':')
        if en == 'Ramallah':
            iso = 'PS'
        key = normalize(en.split(' (')[0])
        by_name = index[iso, key]
        if i in PINNED:
            by_name = [row for row in by_name if row[0] == str(PINNED[i])]
        if not by_name:
            missing.append((i, zh, en, iso))
            continue
        def rank(row):
            return (key in (normalize(row[1]), normalize(row[2])), int(row[14]))
        geo = max(by_name, key=rank)
        if geo[0] in used:
            missing.append((i, en, 'duplicate', geo[2]))
        used.add(geo[0])
        if audit or len(by_name) > 1 or not rank(geo)[0]:
            print(i, en, '->', geo[2], geo[0], geo[4], geo[5], geo[10], geo[14])
        continent = next((n for n, end in enumerate((141, 256, 320, 349, 392, 410)) if i <= end),
                         0 if i <= 423 else 2 if i <= 425 else 4)
        # Stable world id, map data and a present-day scale hint, never historical population.
        values = [i, zh, en, region, iso, ccy, traits, continent, int(geo[0]),
                  round(float(geo[4])*1000), round(float(geo[5])*1000), int(geo[14])]
        rows.append('    {' + ', '.join(json.dumps(v, ensure_ascii=False) for v in values) + '},')
    if missing:
        raise SystemExit('Resolve city matches first: ' + str(missing))
    output = '// Generated by scripts/world-cities.py. See docs/world-sources.md for attribution.\n'
    output += '// GeoNames cities5000.zip SHA256 ' + hashlib.sha256(path.read_bytes()).hexdigest() + '\n'
    DESTINATION.parent.mkdir(exist_ok=True)
    DESTINATION.write_bytes((output+'\n'.join(rows)+'\n').encode('utf-8'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--audit', action='store_true')
    options = parser.parse_args()
    generate(options.archive, options.audit)
