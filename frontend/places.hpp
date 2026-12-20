#pragma once

#include <array>
#include <string>

namespace gui {
// UI-only camera and locations. Geography organises the catalogue and never
// acts as a second clock, ledger, or market model.
enum class Place { World, City, Campus, Building, Department, Desk };
enum class Facility { Headquarters, Trade, Works, Treasury };
enum class Room { Director, Management, Board, Sales, Dispatch, Showroom,
                  Production, Warehouse, Quality, Capital, Billing, Archives };
enum class Site { Campus, Port, Bank, Exchange, CityHall, Innovation };
enum class Workshop { Stock, Equipment, Hours };

struct MapView {
    Place where=Place::Campus;
    Facility building=Facility::Headquarters;
    Room room=Room::Director;
    int region=0;
    // The world supplies local time. Leave it negative for the showcase cycle.
    float localHour=-1;
    enum Era { Prewar, Postwar, Industrial, Modern } era=Modern;
    enum CityStyle { Boulevard, Arcades, MillYard, LakeTown } cityStyle=Boulevard;
    Workshop workshop=Workshop::Stock;
    int sites=1;
    bool owned=true,signedOrder=false,pendingManager=false,danger=false;
    int inventory=0,contractCount=0;
    int highlight=-1;
    // Last six observed group balances normalized to the monitor's graph.
    std::array<int,6> balance{};
    int balanceCount=0;
};
struct Landmark {
    float x,y; // 1280 x 620 camera plane
    float width,height;
    // Projected half-depth of the floor diamond and pin height above its centre.
    float cap=0,foot=0;
};
struct Market {
    const char* name;
    const char* city;
    float x,y;
    std::array<const char*,3> sectors;
};

const std::array<Market,8>& markets();
const char* buildingName(Facility id);
const char* roomName(Room room,Workshop type);
const char* siteName(Site site);
Landmark location(const MapView& map,int index);
int placeCount(Place where);
} // namespace gui
