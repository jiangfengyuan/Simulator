# 经营世界的数据来源与使用说明

游戏可完全离线运行。城市、历史序列和陆地轮廓在构建前转换成整数表。打开「财务报表 → 历史与市场」可以对照基准和本局结果，在「城市市场」查看所选城市的资料来源。

选城前可查[首发地点分区表](chronicle/EDITION.md)、[逐城六期档案](chronicle/CITIES.md)及[取值、缺项和资料授权说明](chronicle/README.md)。

## 这些数字能说明什么

- **资料记录**来自下列数据库。年度经营参数优先取上一完整年度。同年统计单列供事后研究，不能提前影响开局。月末汇率和政策利率采用上一个已结束月份的观测值，缺项时回退。遇到单位无法核对的断点，优先保留年度基准。
- **推算**包括缺失年份的回退、早期货币近似、城市规模分档、交通条件、收入向购买力的映射、租金、工资、竞争、产业优势、税费及少数行业的准入日期。资料不够时，一些行业组合会锁定。能开局仅表示游戏支持该组合。
- **模拟**包括企业、个人、订单、信贷风险、灾损、经营决策引起的偏离，以及 2024 年之后的经济路径。市场中的商行代表本地企业客户群，逐笔合同独立核算，地区客户总体共用一个资产负债表。企业名和市场份额均为虚构。未来事件不会按真实结果强制发生。
- 基准用现代地点索引标识市场，部分历史名称、建城时间、疆域归属、法定货币和制度变迁做了分段处理。现实中的同名聚落、跨国都会区、汇率管制、多币并行及法律例外可能更复杂。城市规模取开局前可用的最近人口记录，注明年份和统计范围。现代地名库用来定位地点。聚落前身另有规模上限。地图为示意，不表达边界主张。

## 数据署名与许可

**地名和地图**。项目提供的《世界著名城市与全球大都市名录》主表 410 行保留原编号。另补石家庄、太原、呼和浩特、长春、南昌、南宁、海口、贵阳、拉萨、兰州、西宁、银川、乌鲁木齐、山景城、库比蒂诺和布隆方丹，合计 426 个地点。功能索引中的重复城市不再独立计数。使用 [GeoNames](https://www.geonames.org/export/) 的地点编号、经纬度和现代规模参考，采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。项目做了别名匹配、去重、选择同名地、坐标取整和规模分档。底图使用 [Natural Earth](https://www.naturalearthdata.com/about/terms-of-use/) 的公共领域 1:110m 陆地数据，已简化和三角化。

**世界银行**。来源为 World Bank, World Development Indicators。使用[官方汇率](https://data.worldbank.org/indicator/PA.NUS.FCRF)、[贷款利率](https://data.worldbank.org/indicator/FR.INR.LEND)、[消费价格通胀](https://data.worldbank.org/indicator/FP.CPI.TOTL.ZG)、[实际 GDP 增长](https://data.worldbank.org/indicator/NY.GDP.MKTP.KD.ZG)和[不变价人均 GDP](https://data.worldbank.org/indicator/NY.GDP.PCAP.KD)，按[世界银行数据许可](https://datacatalog.worldbank.org/public-licenses)及 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 注明来源。仅保留覆盖市场和日期，转换为整数并对部分货币重新定标。游戏内指数和推算由项目制作。

**历史产出**。Jutta Bolt 和 Jan Luiten van Zanden 编制的 [Maddison Project Database 2023](https://doi.org/10.34894/INZBF2) 依据 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用。参见 Bolt 与 Van Zanden（2024），[Maddison style estimates of the evolution of the world economy: A new 2023 update](https://doi.org/10.1111/joes.12618)，Journal of Economic Surveys。项目按国家、年份筛选，使用人均产出和人口近似估算相对购买力及增长。购买力序列不充当市场汇率。按[发布方的引用要求](https://www.rug.nl/ggdc/historicaldevelopment/maddison/releases/maddison-project-database-2023?lang=en)附上[两张原始来源表的完整书目](mpd-references.md)。

**国际清算银行**。Bank for International Settlements (BIS), [Central bank policy rates](https://data.bis.org/topics/CBPOL) 与 [Bilateral exchange rates](https://data.bis.org/topics/XRU)。项目选用月末值，过滤地区和日期，转换计量单位并压缩重复记录。游戏及文档的中文表述均为非官方翻译。This is not an official BIS translation. 依照 [BIS 统计数据使用条款](https://data.bis.org/help/legal)，纳入这些统计数据不会给使用者带来任何附加收费。BIS 不保证数据的准确性、完整性或适用性，也不对依赖相关数据产生的损失、损害、责任或费用承担责任。相关统计不包含投资建议。

上述机构均未参与或认可本游戏。模拟结果不应用于现实中的金融、投资、法律或税务决策。

## 经营模型的参考点

- 金融业务分别参考[英格兰银行的银行业务说明](https://www.bankofengland.co.uk/explainers/what-do-banks-do)、[巴塞尔委员会的信用风险管理原则](https://www.bis.org/committees/bcbs/basel-consolidated-guidelines/module/cri/10)、[保险经纪企业收入披露](https://www.sec.gov/Archives/edgar/data/354190/000119312509021344/d10k.htm)和[资管企业管理费披露](https://www.sec.gov/Archives/edgar/data/2012383/000119312526071966/blk-20251231.htm)。资金成本、抽成、费率、准备金、佣金冲回期、回收率和每人可服务的客户数为游戏参数。
- 中国内地部分准入以[市场监管总局的个体经营历史回顾](https://www.samr.gov.cn/djzcj/gzdt/art/2023/art_f04d34c52e9b400dac8596cf54750d97.html)、[商业银行法第十三条](https://www.samr.gov.cn/zw/zfxxgk/fdzdgknr/bgt/art/2023/art_35aff5bda2374572b8eb87cafcd1541a.html)、[基金管理公司管理办法](https://www.csrc.gov.cn/csrc/c106256/c1653930/content.shtml)、[2009 年保险经纪规定](https://www.moj.gov.cn/pub/sfbgw/flfggz/flfggzbmgz/201004/t20100428_144793.html)和[2013 年修订](https://www.moj.gov.cn/pub/sfbgw/flfggz/flfggzbmgz/201311/t20131119_145367.html)作参照。自营分别选取城市商业银行、基金管理公司和保险经纪公司作为例子。小团队与持牌机构合作是抽象的游戏路径。审核天数、信用分、团队条件和可经营的业务范围均经过简化。
- 建城与市场变化参考[深圳市政府](https://www.sz.gov.cn/szstory/202212/content/post_10330709.html)、[巴西联邦区议会](https://www.cl.df.gov.br/pt/historia-e-memoria-giro-pela-historia)、[库比蒂诺市史](https://www.cupertino.gov/Your-City/About-Cupertino/History)和[世贸组织中国成员资料](https://www.wto.org/english/thewto_E/countries_E/china_E.htm)。游戏按阶段改变通关成本，具体关税与运输时长为估算。
- 部分货币转换参考[欧洲央行](https://www.ecb.europa.eu/euro/intro/html/index.en.html)、[国际货币基金组织数据变动说明](https://data.imf.org/en/Datasets/WEO/Changes-to-the-Database)、[以色列银行](https://www.boi.org.il/en/economic-roles/coins/)、[阿塞拜疆央行](https://www.cbar.az/page-4/history?language=en)、[阿联酋央行](https://centralbank.ae/en/museum/)及[津巴布韦储备银行公告](https://www.rbz.co.zw/documents/press/2024/July/PRESS_STATEMENT_ON_ZiG_CURRENCY_CODE.pdf)。已知换算按合同签订与结汇时点处理。无法可靠换算时保留集团合同账面价值。

## 维护者复建

正常构建直接使用仓库中的整数表，无需网络或原始工作簿。只有重算数据时才需要原始输入。资源可能随发布机构更新，复现旧版须核对各生成文件头部的 SHA-256。请把输入保存在忽略目录 `build/world-data` 中。

| 文件 | 原始输入 |
| --- | --- |
| `cities5000.zip` | [GeoNames 城镇数据](https://download.geonames.org/export/dump/cities5000.zip)，另需在仓库根目录放置原始 `World_Cities_Directory.md` |
| `mpd.xlsx` | [MPD 2023 工作簿](https://dataverse.nl/api/access/datafile/421302) |
| `policy.zip`、`fx.zip` | BIS 的[政策利率](https://data.bis.org/static/bulk/WS_CBPOL_csv_col.zip)与[双边汇率](https://data.bis.org/static/bulk/WS_XRU_csv_col.zip) |
| `land.zip` | [Natural Earth 陆地轮廓](https://naturalearth.s3.amazonaws.com/110m_physical/ne_110m_land.zip) |
| 五个 `指标代码.json` | 以[世界银行汇率接口](https://api.worldbank.org/v2/country/all/indicator/PA.NUS.FCRF?format=json&date=1960:2024&per_page=21000)为例，将代码替换为 `PA.NUS.FCRF`、`FR.INR.LEND`、`FP.CPI.TOTL.ZG`、`NY.GDP.MKTP.KD.ZG` 和 `NY.GDP.PCAP.KD`，各保存一份 |

```sh
python -X utf8 scripts/world-cities.py build/world-data/cities5000.zip --audit
python -X utf8 scripts/world-history.py build/world-data
python -X utf8 scripts/world-land.py build/world-data/land.zip
```

先检查同名地点和币制断点，再审阅 `src/world/cities.inc`、`history.inc`、`exchange.inc`、`frontend/business/land.inc` 与书目的差异。城市编号进入存档，禁止重排。更新基准或规则时，重新运行整表开局、跨月回款、长期经营、复盘及存档交换测试。
