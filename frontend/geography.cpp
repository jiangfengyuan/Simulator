#include "places.hpp"

namespace gui {
const std::array<Market,8>& markets() {
    static const std::array<Market,8> list={{
        {"东亚","鹭湾市",1012,259,{{"retail","manufacturing","software"}}},
        {"东南亚","南屿市",944,373,{{"logistics","hospitality","food"}}},
        {"大洋洲","珊瑚港",1113,474,{{"mining","agriculture","sport"}}},
        {"欧洲","北峡市",638,171,{{"finance","research","education"}}},
        {"北美洲","松岭市",326,220,{{"telecom","media","health"}}},
        {"南美洲","海岬市",457,427,{{"energy","wholesale","environment"}}},
        {"非洲","金岸市",641,330,{{"construction","rental","personal"}}},
        {"西亚","白沙湾",814,267,{{"property","energy","logistics"}}}
    }};
    return list;
}
} // namespace gui
