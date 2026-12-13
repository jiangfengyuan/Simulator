#include "engine.hpp"

namespace world {
using namespace engine;
namespace {
// Simulation assumptions, expressed in local operating-day costs and percent
// of billed work. These are game design parameters, not historical surveys.
struct Model {
    const char* regular;
    const char* volume;
    const char* priority;
    int overhead, variable;
    const char* decision;
};
constexpr Model models[]={
    {"产地批发","收购站","生鲜直供",12,3,"种植占用地块，收成有波动。提前找好销路，减少采后损耗。"},
    {"建材商","散装长协","精选矿料",185,14,"先看剩余储量。勘探能补充储量，矿价低时要算清开采成本。"},
    {"装配厂","批量代工","精密定制",35,5,"加班可缩短生产周期，返工会额外占用设备和材料。"},
    {"园区供能","基础负荷","保供客户",35,3,"大批供能容易过载，备用容量可降低单位成本。"},
    {"社区回收","集中收运","精细分类",52,7,"设备能降低处理成本。运量越大，越要预留返工与回款资金。"},
    {"分项施工","总包项目","紧急改造",28,4,"签约收两成，进度款累计至一半，竣工后再按账期收余款。"},
    {"街区分销","大宗批发","优选专供",0,0,"大批有折扣，先算赊销期间的资金缺口，再决定采购量。"},
    {"社区居民","实惠团购","品质家庭",0,0,"看顾客愿付的价格和货架库存。更高的销量也可能带来更低的利润。"},
    {"普通配送","拼车专线","限时直送",56,6,"拼车可分摊成本，直送缩短在途时间。延误会影响复购。"},
    {"到店堂食","团餐预订","精品菜单",120,12,"餐位和备餐时间决定翻台，过量备料会在日结时损耗。"},
    {"散客住宿","团队协议","商务客房",182,12,"按间夜出售，空房不能留到明天。旺季提价前先看入住需求。"},
    {"企业订阅","标准部署","专属服务",38,5,"部署完成后还需维护。现有客户占用支持席位，续费取决于口碑。"},
    {"家庭宽带","批量接入","专线客户",10,3,"开通会占用线路，扩容后再签更多用户，留意续约质量。"},
    {"周转贷款","稳健企业","成长企业",0,0,"比较审核支出、预计损失和回款日。合作只赚服务费，自营才收本息。"},
    {"街区铺位","长期整租","精装商铺",20,2,"租约持续占用铺位。比较空置损失、每期维护费用和租金。"},
    {"设备短租","批量租用","急需设备",23,6,"设备租出后不能再租，归还时可能需要维修。"},
    {"技术开发","标准试制","独家研发",56,8,"试制失败可以追加预算。验收后的许可续费有不确定性。"},
    {"上门维修","社区联保","应急抢修",25,8,"提高诊断能力能减少返修。急修报价较高，交付期限也更紧。"},
    {"常规班","企业团课","精品小班",19,5,"开班前确认预收与师资，结业后预留续读名额。"},
    {"家庭照护","社区预约","专人照护",60,12,"合资格员工和预约档期限制接待量，预留工资等候回款。"},
    {"内容制作","批量发行","独家授权",73,9,"发行前需要制作资金，后续版税取决于客户是否继续授权。"},
    {"公开售票","团体票务","精品活动",340,18,"场馆有固定开销。只收预售款不办活动会退款并损失信用。"},
    {"家庭投保","基础保障","综合保障",0,0,"比较佣金、保障需求和退保率，退保期后仍有续保机会。"},
    {"均衡配置","稳健委托","成长组合",0,0,"管理费按受托资产计提，组合回撤可能引发赎回。"}
};
static_assert(sizeof(models)/sizeof(*models)==RouteCount,"route profile missing");
}
namespace engine {
int operatingRate(int k) {return models[k].overhead;}
int variableRate(int k) {return models[k].variable;}
std::string position(const World& w,Unit& u,int segment) {
    require(segment>=0 && segment<3,"客群无效");
    u.segment=segment;
    const bool specialist=!starting(u) && financial(u.kind);
    const auto name=std::string(audienceName(u.kind,segment));
    if(specialist) {
        u.risk=segment==1?0:segment==2?2:1;
        u.quality=1;
        if(u.kind==Bank) {
            const auto m=localMarket(w,u);
            u.rate=bounded(m.econ.lending+(segment==1?145:segment==2?365:174),150,3600);
            u.term=segment==1?30:segment==2?90:30;
            u.price=100;
            return name+" · 年利率 "+pct(u.rate)+" · "+to_string(u.term)+" 天 · "+
                (u.risk==0?"审慎":u.risk==2?"进取":"均衡");
        }
        u.price=segment==1?94:segment==2?108:100;
        return name+" · "+(u.risk==0?"审慎":u.risk==2?"进取":"均衡")+" · 参考价 "+to_string(u.price)+"%";
    }
    u.quality=segment==1?0:segment==2?2:1;
    u.price=segment==1?92:segment==2?119:100;
    return (starting(u)?productName(u):name)+" · 参考价 "+to_string(u.price)+"% · "+gradeName(u.quality);
}
}
const char* audienceName(int k,int segment) {
    const auto& m=models[k];
    return segment==1?m.volume:segment==2?m.priority:m.regular;
}
std::string operatingTip(const Unit& u) {
    if(starting(u)) return "目前通过"+productName(u)+"收取服务费。先完成服务，再组建团队和申请资格。";
    return models[u.kind].decision;
}
Offer compareOffer(const World& w,int id,int segment) {
    auto* current=site(w,id);
    require(current!=nullptr,"请选择有效网点");
    Unit plan=*current;
    Offer result;
    result.terms=position(w,plan,segment);
    result.customer=starting(plan)?(segment==0?"常规服务":segment==1?"基础服务":"深度服务"):
        audienceName(plan.kind,segment);
    result.quote=offerFor(w,plan,0);
    return result;
}
Amount siteOverhead(const World& w,const Unit& u) {
    if(starting(u) || !operatingRate(u.kind)) return 0;
    const auto m=localMarket(w,u);
    // A second room or production line shares the original fixed services.
    return ratio(m.rent+m.wage,operatingRate(u.kind)*(100+30*(u.equipment-1)),10000);
}
Amount siteCost(const World& w,const Unit& u) {
    const auto m=localMarket(w,u);
    return m.rent+siteOverhead(w,u)+std::max(payroll(w,u),ratio(m.wage*u.staff,100+25*u.shift,100));
}
} // namespace world
