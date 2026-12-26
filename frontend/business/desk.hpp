#pragma once

#include "../app.hpp"
#include "world/client.hpp"
#include "chronicle/chronicle.hpp"

namespace gui {
// One controller for the native window. All mutations go through the same
// preview / revision / persistence boundary used by the text client.
class WorldDesk {
public:
    explicit WorldDesk(App& owner):a(owner){}
    static bool parseLaunch(App&,int,char**,Options&,std::string&);
    bool prepare(std::string& error);
    bool initialize(std::string& error);
    int check();
    int week() const;
    std::string resumeStatus() const;
    bool animated() const;
    int nextUpdateMs() const;
    void update();
    void pause();
    bool canFind() const {return playing() && pop==None;}
    int overlay() const {return pop==None?0:400+int(pop);}
    void modal();
    void render();
    void key(SDL_Scancode k);
    void finishInput();
    std::string caption,hint,directory;
    bool checking=false,offscreen=false,motionPreview=false;
private:
#ifdef __APPLE__
    friend class MacDesktop;
#endif
    using Amount=world::Amount;
    using Tick=world::Tick;
    using Op=world::Op;
    using Text=std::string;
    using InputHandler=std::function<Text(const Text&)>;
    enum Screen { Home, Setup, Archives, Today, Offers, Jobs, People, Finance, Group, Cities, Studio };
    enum Overlay { None, Confirm, Routes, Help, Statement, Error, Notice, Quit, Sources, SkipDay, Almanac, Disposition, Period, Forecast, Conflict };
    enum Purpose { Headquarters, Partner, Expansion };
    App& a;
    Renderer& r() const {return *a.renderer_;}
    const world::World& w() const {return session->query();}
    const world::Unit& u() const {return *world::site(w(),selected);}
    bool playing() const {return screen>=Today && session && session->loaded();}
    Text money(Amount amount) const {return world::cash(w(),amount);}
    Text title() const;
    Text locationName(int id) const;
    Text quoteLine(const world::Quote& q) const;
    void label(const Text&,float x,float y,float width,int size=15,Color color=theme::Ink,
               bool bold=false,Align align=Align::Left);
    void metric(const Text&,const Text&,float x,float y,float width,Color color=theme::Pine);
    void button(const Text&,float,float,float,float,Action,Style=Style::Plain,Icon=Icon::None,bool=false);
    void act(const Text&,float,float,float,float,Op,Amount=0,int target=0,int option=0,Style=Style::Plain,bool=false);
    void choice(const std::vector<Text>& options,int current,float x,float y,float width,
                const std::function<void(int)>& action,float height=36);
    void end(float y);
    void open(Screen next);
    void popup(Overlay);
    void info(Text title,Text message,bool error=false);
    void edit(Text title,Text detail,Text initial,InputHandler handler);
    void amount(Text title,Op op,Amount initial=0,int target=0,int option=0);
    void integer(Text title,Text detail,int initial,int low,int high,std::function<void(int)>);
    void preview(world::Command cmd,Text title={});
    void propose(Op op,Amount value=0,int target=0,int option=0,Text title={});
    void commit();
    bool staffRunning() const;
    void recommend();
    void simulate(Tick target,bool continuous=false);
    void play(int scale);
    void advanceDate();
    void scan();
    std::string unused(const std::string& stem) const;
    bool enter(const Text& slot,bool create,Text& error);
    void start(bool guided);
    void load(const Text& name);
    bool showConflict();
    void select(int id);
    void branchCopy();
    void landing();
    struct Opening {
        int city,year,kind;
        float hour;
        const char* scene;
        const char* prompt;
    };
    const Opening& opening() const;
    void browse(int delta);
    void previewOpening();
    int featured=0;
    static constexpr int OpeningCount=4;
    void cityscape(Rect area,int city,int year,int kind,float hour,int stock,bool open,Color backing);
    GeometryBuffer cityInk;
    Motion pageMark,workMark,dayMark,pauseMark,storyMark,storyReveal,daylight,breakdown;
    int displayedStory=-1;
    Tick lightDay=-1;
    Tick markDay=-1;
    int markUnit=-1,markRoute=-1;
    void setup();
    void archives();
    void nav();
    void dayClock(float x);
    void today();
    void recentActivity(float x,float y,float width);
    float priorities(float x,float y,float width);
    float alternatives(float x,float y,float width);
    void offers();
    void jobs();
    void people();
    void finance();
    void group();
    void statement();
    void period();
    void cashForecast();
    void atlas(Purpose purpose);
    void atlasMap(Rect area,Tick now,const std::vector<int>& ids,int selectedId,int home,bool allowed);
    void cities();
    void showHistory(int place,int activity,int tab=0);
    void almanac();
    void review();
    void resolution();
    void switchLocal(int place);
    void crossExample();
    void blocks(float x,float top,float width,float height);
    float holdingsDetail(float x,float top,float width);
    bool stopped() const;
    int subject=3,subjectKind=world::Retail,historyTab=0;
    void routes();
    void chooseRoute(int kind);
    void studio();
    void scene(Rect area,Place where,Facility facility=Facility::Headquarters,Room room=Room::Director);
    void guide();
    void workflow(float x,float y,float width,bool first,const world::Quote& q,const world::Job* job,Op op);
    Screen screen=Home;
    Overlay pop=None;
    Purpose purpose=Headquarters;
    world::Options startup;
    world::ScenarioSpec spec;
    std::unique_ptr<world::Session> session;
    world::Preview proposed;
    std::vector<App::Slot> slots;
    InputHandler finishEdit;
    Text slot,archiveName,heading,explanation,filter,region,feedback;
    Tick feedbackAt=0,skipTarget=0;
    int selected=1,speed=0,resumeSpeed=1,kind=world::Retail,destination=4;
    int continent=-1,listPage=0,archivePage=0,routePage=0,groupPage=0,statementTab=0;
    int stock=100,count=0,jobPage=0,ledgerPage=0,holdingPage=0,pinnedJob=0,reportDays=7;
    bool holdings=false;
    bool archiveOnly=false,unlockedOnly=false,choosePartner=false,guideRetail=false;
    // View-only transforms, independent of the active city and save data.
    struct Camera {
        Rect bounds{};
        float scale=1,dx=0,dy=0;
        int subject=-1;
        void move(float factor,Point pivot,Point delta,bool studio);
    } atlasCamera,studioCamera;
    Motion marketLink;
    int linkFrom=0,linkTo=0;
    struct Coastline {
        float x=0,y=0,scale=0;
        std::vector<SDL_Vertex> vertices;
    } coastline;
    Uint64 lastTime=0,fraction=0;
    Place where=Place::Campus;
    Facility building=Facility::Headquarters;
    Room room=Room::Director;
};
} // namespace gui
