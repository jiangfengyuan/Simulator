#include "model.hpp"
#include <atomic>
#include <cstring>
#include <future>
#include <system_error>

namespace gui { namespace gfx {
namespace {
void quad(Mesh& m,uint a,uint b,uint c,uint d) {
    m.indices.insert(m.indices.end(),{a,b,c,a,c,d});
}
}
void Builder::face(V3 a,V3 b,V3 c,V3 d,Palette p) {
    a=pose.map(a);b=pose.map(b);c=pose.map(c);d=pose.map(d);
    const auto normal=normalize(cross(b-a,d-a));
    const uint k=uint(mesh.vertices.size()),colour=p.paint|(p.finish<<24);
    for(auto v:{a,b,c,d}) mesh.vertices.push_back({v,normal,colour,tag});
    quad(mesh,k,k+1,k+2,k+3);
}
void Builder::box(float x,float y,float z,float w,float d,float h,Palette p) {
    ++mesh.objects;
    const float a=x-w*.5f,b=x+w*.5f,c=y-d*.5f,e=y+d*.5f,t=z+h;
    face({a,c,t},{b,c,t},{b,e,t},{a,e,t},p);
    if(h<=0) return;
    face({a,e,z},{b,e,z},{b,c,z},{a,c,z},p);
    face({a,c,z},{b,c,z},{b,c,t},{a,c,t},p);
    face({b,c,z},{b,e,z},{b,e,t},{b,c,t},p);
    face({b,e,z},{a,e,z},{a,e,t},{b,e,t},p);
    face({a,e,z},{a,c,z},{a,c,t},{a,e,t},p);
}
void Builder::tube(V3 a,V3 b,float r,Palette p,int n,float taper) {
    ++mesh.objects;
    V3 dir=normalize(b-a),u=normalize(cross(dir,std::abs(dir.z)<.95f?V3{0,0,1}:V3{0,1,0})),v=cross(dir,u);
    for(int i=0;i<n;++i) {
        auto point=[&](float t) {return u*(r*std::cos(t))+v*(r*std::sin(t));};
        V3 s=point(2*pi*i/n),t=point(2*pi*(i+1)/n);
        face(a+s,a+t,b+t*taper,b+s*taper,p);
        // Caps use a triangle fan without extra degenerate triangles.
        if(i>0 && i<n-1) for(int top=0;top<2;++top) {
            const uint k=uint(mesh.vertices.size());
            for(V3 offset:{u*r,top?s:t,top?t:s})
                mesh.vertices.push_back({pose.map(top?b+offset*taper:a+offset),pose.turn(top?dir:dir*(-1)),p.paint|(p.finish<<24),tag});
            mesh.indices.insert(mesh.indices.end(),{k,k+1,k+2});
        }
    }
}
void Builder::oval(float x,float y,float z,float w,float d,float h,Palette p,int rings,int slices,float irregular) {
    ++mesh.objects;
    const uint start=uint(mesh.vertices.size());
    for(int i=0;i<=rings;++i) {
        const float latitude=pi*(i/float(rings)-.5f);
        for(int j=0;j<slices;++j) {
            const float a=2*pi*(j+(i%2)*.43f)/slices;
            V3 n={std::cos(a)*std::cos(latitude),std::sin(a)*std::cos(latitude),std::sin(latitude)};
            V3 point=V3{x,y,z}+V3{w*n.x,d*n.y,h*n.z}*(1+(i && i!=rings?vary(-irregular,irregular):0.f));
            V3 normal=normalize({n.x/w,n.y/d,n.z/h});
            mesh.vertices.push_back({pose.map(point),pose.turn(normal),p.paint|(p.finish<<24),tag});
            if(i) {
                const uint b=start+(i-1)*slices+j,c=start+(i-1)*slices+(j+1)%slices;
                if(i>1) mesh.indices.insert(mesh.indices.end(),{b,c,c+slices});
                if(i<rings) mesh.indices.insert(mesh.indices.end(),{b,c+slices,b+slices});
            }
        }
    }
}

std::uint64_t sceneKey(const View& v,const Preferences& p) {
    const auto& m=v.map;
    std::uint64_t id=std::uint64_t(m.where)+1;
    auto add=[&](int n){id=id*1099511628211ull+unsigned(n);};
    add(seasonOf(v.week));add(p.detail);add(p.activity);add(p.vegetation);add(p.lod);
    switch(m.where) {
        case Place::City: add(m.region);add(m.era);add(m.cityStyle);add(std::min(5,m.sites));break;
        case Place::Campus:add(std::min(5,m.sites));add(m.signedOrder);break;
        case Place::Building:add(int(m.building));add(int(m.workshop));break;
        case Place::Department:add(int(m.room));add(int(m.workshop));break;
        case Place::Desk:
            add(m.sites>1);add(m.balanceCount);
            for(int n:m.balance) add(n);
            break;
        default:break;
    }
    return id;
}

namespace {
void assemble(Mesh& m,const View& v,const Preferences& p,unsigned workers) {
    // Each zone has an independent builder and PRNG. Concatenating in stable
    // zone order gives identical primitive IDs on 1 or N cores, including the
    // primitive index used by the ray tracer to read a hit material.
    const bool city=v.map.where==Place::City;
    const unsigned count=city?42:5;
    if(!workers) workers=processor().workers;
    workers=std::min(workers,count);
    std::vector<Mesh> parts(count);
    std::atomic<unsigned> next{0};
    auto build=[&] {
        for(;;) {
            unsigned job=next.fetch_add(1,std::memory_order_relaxed);
            if(job>=count) return;
            auto& part=parts[job];
            const unsigned reserve=city?26000:108000;
            part.vertices.reserve(reserve);part.indices.reserve(reserve*2);
            Builder b{part,v.map,seasonOf(v.week),p.detail,p.activity,p.vegetation,p.lod};
            b.seed=101u+job*382003u+(city?unsigned(v.map.region)*10033u:0u);
            if(city) {
                if(!job) b.city();
                else if(job<=6) b.citySite(int(job)-1);
                else b.cityBlock(int(job-7)%7-3,int(job-7)/7-3);
            } else if(!job) b.campus();
            else b.campusEdge(int(job)-1);
        }
    };
    std::vector<std::future<void>> jobs;
    for(unsigned i=1;i<workers;++i) {
        try { jobs.emplace_back(std::async(std::launch::async,build)); }
        catch(const std::system_error&) { break; }
    }
    build();
    for(auto& done:jobs) done.get();
    // Reserve once, including moving objects, to avoid a second allocation
    // when appending cars/pedestrians to a large district.
    std::size_t nv=0,ni=0;
    for(const auto& part:parts) {nv+=part.vertices.size();ni+=part.indices.size();}
    m.vertices.reserve(nv+62000);m.indices.reserve(ni+115000);
    for(auto& part:parts) {
        const uint offset=uint(m.vertices.size());
        m.vertices.insert(m.vertices.end(),part.vertices.begin(),part.vertices.end());
        const auto n=m.indices.size();
        m.indices.resize(n+part.indices.size());
        const auto* src=part.indices.data();
        auto* dest=m.indices.data()+n;
        for(std::size_t k=0;k<part.indices.size();++k) dest[k]=offset+src[k];
        m.objects+=part.objects;
        m.fixtures.insert(m.fixtures.end(),part.fixtures.begin(),part.fixtures.end());
        part=Mesh{};
    }
}
}
// Must match motionAt in materials.h. The raster, ray intersection and
// velocity passes use absolute time, so dropped frames never accumulate drift.
V3 motionOffset(uint tag,float time) {
    const uint type=(tag>>8)&255u;
    if(!type) return {};
    const bool car=type<5;
    const float phase=float((tag>>16)&255u)/256.f;
    const float t=phase+time/(car?34.f:265.f);
    const float distance=((type&1u)?-1.f:1.f)*(t-std::floor(t)-.5f)*(car?1650.f:875.f);
    const float z=car?0.f:.14f*std::sin(time*8.1f+phase*37.f);
    return ((type-1)&2u)?V3{0,distance,z}:V3{distance,0,z};
}
Mesh buildMesh(const View& v,const Preferences& p,unsigned workers) {
    Mesh m;
    m.key=sceneKey(v,p);
    Builder b{m,v.map,seasonOf(v.week),p.detail,p.activity,p.vegetation,p.lod};
    switch(v.map.where) {
        case Place::City:
        case Place::Campus: assemble(m,v,p,workers);break;
        case Place::Department:
        case Place::Building:b.interior();break;
        case Place::Desk:b.desktop();break;
        case Place::World:b.atlas();break;
    }
    // Static geometry remains resident. Build each moving part in local
    // coordinates once and only change instance transforms as time advances.
    m.staticIndices=uint(m.indices.size());
    if(v.map.where==Place::Campus || v.map.where==Place::City) b.streetlife();
    for(uint i=m.staticIndices;i<m.indices.size();i+=3) {
        const auto tag=m.vertices[m.indices[i]].object;
        if(m.moving.empty() || m.moving.back().tag!=tag) m.moving.push_back({i,0,tag});
        m.moving.back().count+=3;
    }
    if(m.fixtures.size()>maxFixtures) {
        auto priority=[](const Fixture& f) {
            const auto p=f.position;
            return (p.x*p.x+p.y*p.y)/(p.w*p.w);
        };
        std::stable_sort(m.fixtures.begin(),m.fixtures.end(),[&](const Fixture& a,const Fixture& b){
            return priority(a)<priority(b);
        });
        m.fixtures.resize(maxFixtures);
    }
    return m;
}
}} // namespace gui::gfx
