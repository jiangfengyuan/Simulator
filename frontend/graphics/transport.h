// Shared transport for the DXR and Metal backends. Only the intersection,
// vertex fetch and quad exchange intrinsics differ. Distances are model units.
#ifdef __METAL_VERSION__
#define RAY_ARGS , instance_acceleration_structure scene, device const Model* vertices, device const uint* indices, device const uint* starts, constant Uniforms& d
#define RAY_PASS , scene,vertices,indices,starts,d
#define SHUFFLE(x,i) quad_shuffle((x),ushort(i))
#define UNROLL_PATH
#else
#define RAY_ARGS
#define RAY_PASS
#define SHUFFLE(x,i) QuadReadLaneAt((x),(i))
#define UNROLL_PATH [loop]
#endif
struct Hit {
    float distance;
    uint primitive;
    uint code;
    uint tag;
    float3 n;
};
struct Irradiance {
    float3 indirect;
    float3 reflection;
    float sun;
    float hitDistance;
};
float3 cosineRay(float3 n,float2 u) {
    float3 a=normalize(cross(n,abs(n.z)<.98?float3(0,0,1):float3(0,1,0)));
    float3 b=cross(n,a);
    float r=sqrt(u.x),phi=6.2831853*u.y;
    return a*(r*cos(phi))+b*(r*sin(phi))+n*sqrt(max(0.0f,1.0f-u.x));
}
float2 randomPair(float2 pixel,float stepIndex,CONST d) {
    // Decorrelate dimensions and bounce indices, then rotate a progressive
    // 2D sequence per pixel. Permuting the frame bits keeps each 2^n sample
    // block intact without locking GGX selection to a diffuse direction.
    uint2 q=uint2(pixel*32.0f);
    uint h=q.x*0x9e3779b9u ^ q.y*0x85ebca6bu ^ uint(stepIndex)*0xc2b2ae35u;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
    float2 shift=float2(h&65535u,h>>16)*(1.0f/65536.0f);
    float index=float(uint(d.quality.w)^(h>>22));
    return fract01(shift+index*float2(.754877666f,.569840296f));
}
float blocked(float3 pos,float3 dir,float range RAY_ARGS) {
#ifdef __METAL_VERSION__
    intersector<triangle_data,instancing> query;
    query.accept_any_intersection(true);
    ray probe(pos,dir,.055f,range);
    return query.intersect(probe,scene,255u).type!=intersection_type::none?1.0f:0.0f;
#else
    RayDesc ray;
    ray.Origin=pos;ray.TMin=.055;ray.TMax=range;ray.Direction=dir;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE> query;
    query.TraceRayInline(scene,RAY_FLAG_NONE,255,ray);
    while(query.Proceed()) {}
    return query.CommittedStatus()==COMMITTED_TRIANGLE_HIT?1:0;
#endif
}
Hit closest(float3 origin,float3 dir,float range,bool interpolate RAY_ARGS) {
    Hit h;
    h.distance=0;h.primitive=0;h.code=0;h.tag=0;h.n=float3(0,0,1);
#ifdef __METAL_VERSION__
    intersector<triangle_data,instancing> query;
    ray probe(origin,dir,.061f,range);
    auto res=query.intersect(probe,scene,255u);
    if(res.type==intersection_type::none) return h;
    h.distance=res.distance;
    h.primitive=starts[res.instance_id]+res.primitive_id;
    auto a=vertices[indices[h.primitive*3]];
    h.code=a.colour;h.tag=a.tag;
    h.n=float3(a.n);
    if(interpolate) {
        float2 uv=res.triangle_barycentric_coord;
        float3 b=float3(vertices[indices[h.primitive*3+1]].n);
        float3 c=float3(vertices[indices[h.primitive*3+2]].n);
        h.n=normalize(h.n*(1-uv.x-uv.y)+b*uv.x+c*uv.y);
    }
#else
    RayDesc ray;
    ray.Origin=origin;ray.TMin=.061;ray.TMax=range;ray.Direction=dir;
    RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
    q.TraceRayInline(scene,RAY_FLAG_NONE,255,ray);
    while(q.Proceed()) {}
    if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT) return h;
    h.distance=q.CommittedRayT();
    h.primitive=q.CommittedPrimitiveIndex()+q.CommittedInstanceID();
    uint offset=indices.Load(h.primitive*12)*32;
    uint2 data=vertices.Load2(offset+24);
    h.code=data.x;h.tag=data.y;
    h.n=asfloat(vertices.Load3(offset+12));
    if(interpolate) {
        float2 uv=q.CommittedTriangleBarycentrics();
        uint2 ids=indices.Load2(h.primitive*12+4);
        float3 b=asfloat(vertices.Load3(ids.x*32+12));
        float3 c=asfloat(vertices.Load3(ids.y*32+12));
        h.n=normalize(h.n*(1-uv.x-uv.y)+b*uv.x+c*uv.y);
    }
#endif
    return h;
}
float rayReach(CONST d) {
    return d.trace.w<1.5?280.0f:(d.trace.w<2.5?850.0f:1800.0f);
}
float3 traceFixture(Finish m,float3 p,float3 v,float2 seed,int id RAY_ARGS) {
    float4 source=d.sources[id];
    float kind=d.power[id].w;
    float2 u=(seed-.5f)*source.w*(kind>2.5?.12f:.043f);
    float3 delta=kind<1.5?float3(u,0):kind>3.5?float3(0,u):float3(u.x,0,u.y);
    float3 to=source.xyz+delta-p;
    float reach=length(to);
    if(reach<.37 || reach>=source.w || dot(m.n,to)<=0.0) return float3(0,0,0);
    if((d.lighting.w>2.5 || d.samples.w>.5) &&
        blocked(p+m.n*.117f,to/reach,reach-.25f RAY_PASS)>.5) return float3(0,0,0);
    return fixtureRadiance(m,p,v,id,delta,d);
}
float3 localLight(Finish m,float3 p,float3 v,float2 seed RAY_ARGS) {
    // Desktop and office lights overlap. Sampling just the strongest one
    // would produce a hard line where lamp and monitor exchange rank.
    if(d.player.y>=3.0f) {
        float3 sum=float3(0,0,0);
        for(int i=0;i<int(d.historyInfo.w);++i) {
            float3 to=d.sources[i].xyz-p;
            float facing=d.power[i].w<1.5f?to.z:d.power[i].w>3.5f?-to.x:-to.y;
            if(facing<=0.0f || dot(to,to)>1.19f*d.sources[i].w*d.sources[i].w) continue;
            float2 u=fract01(seed+float(i)*float2(.32651f,.64133f));
            sum+=traceFixture(m,p,v,u,i RAY_PASS);
        }
        return sum;
    }
    int id=keyFixture(p,m.n,d);
    if(id<0) return float3(0,0,0);
    return traceFixture(m,p,v,seed,id RAY_PASS);
}
float3 emittedAt(uint code,float3 p,float3 n,float3 base,CONST d) {
    uint id=code>>24;
    if(id==10u) return base*(.64f+3.94f*(1-d.sky.w));
    if(id==15u) return base*1.43f;
    if(id==4u) return paneEmission(p,n,d);
    return float3(0,0,0);
}
float4 integrate(float3 origin,float3 dir,float2 pixel,int bounces RAY_ARGS) {
    float first=0;
    float3 value=float3(0,0,0),throughput=float3(1,1,1);
    UNROLL_PATH for(int i=0;i<bounces;++i) {
        Hit h=closest(origin,dir,rayReach(d),false RAY_PASS);
        if(h.distance<=0) {
            value+=environment(dir,d)*throughput;
            break;
        }
        if(i==0) first=h.distance;
        float3 n=dot(h.n,dir)>0?-h.n:h.n;
        float3 colour=rgbOf(h.code);
        float3 hit=origin+dir*h.distance;
        float3 local=hit+n*.157;
        float nl=saturate(dot(n,d.sun.xyz));
        float sun=nl>0 && d.sun.w>.001?1-blocked(local,d.sun.xyz,1170 RAY_PASS):0;
        float3 next=emittedAt(h.code,hit,n,colour,d)+colour*(sunColour(d)*(nl*sun*d.sun.w*1.33)+.049f*d.sky.xyz);
        if(i==0 && d.historyInfo.w>.5 && d.player.y>=3.0) {
            Finish diffuse;
            diffuse.n=n;diffuse.base=colour;diffuse.metal=0;diffuse.rough=.78;
            diffuse.ao=1;diffuse.coat=0;diffuse.emit=float3(0,0,0);
            next+=localLight(diffuse,hit,-dir,randomPair(pixel,9,d) RAY_PASS);
        }
        value+=throughput*next;
        throughput*=colour*.72f;
        if(max(throughput.r,max(throughput.g,throughput.b))<.023 || i+1>=bounces) break;
        origin=local;
        dir=cosineRay(n,randomPair(pixel+43.1f,i+6.0f,d));
    }
    return float4(min(float3(3,3,3),value),first);
}
// Rotate donors across each 2x2 quad. A sample can only cross a triangle
// boundary on a continuous plane of the same material. Different gloss
// classes, thin geometry, silhouettes and depth breaks always trace locally.
Irradiance traceLighting(Finish m,float3 p,float2 pixel,bool active,uint key,uint code,float footprint,
                         float sun RAY_ARGS) {
    Irradiance result;
    const bool path=d.quality.z>2.5;
    const float3 n=m.n;
    const float3 origin=p+n*.157;
    const float3 view=eyeDirection();
    const bool spec=m.rough<(.16+.17*d.trace.z) && d.quality.y>.5;
    const bool coarse=m.rough>.33;
    uint frame=uint(d.quality.w);
    uint lane=(uint(pixel.x)&1u)|((uint(pixel.y)&1u)<<1);
    uint donor=lane;
    if(d.samples.x<2.5) {
        // Use a checkerboard for balanced mode and one sample per quad
        // in economy. Full precision bypasses all sharing.
        bool chooseX=(frame&2u)==0;
        uint peer=lane^(chooseX?1u:2u);
        bool keep=(((lane>>1)^lane^frame)&1u)==0;
        uint src=d.samples.x<1.5?(frame&3u):(keep?lane:peer);
        uint otherKey=SHUFFLE(key,src);
        uint otherCode=SHUFFLE(code,src);
        uint kind=spec?(coarse?2u:1u):0u;
        uint otherKind=SHUFFLE(kind,src);
        float3 dp=p-SHUFFLE(p,src);
        float3 otherNormal=SHUFFLE(n,src);
        bool continuous=code==otherCode && dot(n,otherNormal)>.998 &&
            abs(dot(dp,n))<max(.022,footprint*.126) && dot(dp,dp)<footprint*footprint*18;
        if(active && otherKey && kind==otherKind && (key==otherKey || continuous)) donor=src;
    }
    if(active && d.sun.w>.001 && d.lighting.x>1.5 && dot(n,d.sun.xyz)>0) {
        float3 light=d.sun.xyz;
        if(d.lighting.x>2.5) light=normalize(light+cosineRay(light,randomPair(pixel,1,d))*(path?.036:.012));
        sun=1-blocked(origin,light,1680 RAY_PASS);
    }
    float3 incoming=float3(0,0,0);
    if(active && donor==lane && (path || d.lighting.y>1.5)) {
        float3 bounce=cosineRay(n,randomPair(pixel,2,d));
        if(path) incoming=integrate(origin,bounce,pixel,int(d.samples.y) RAY_PASS).xyz*.67f-.25f*d.sky.xyz;
        else incoming=-.178*d.sky.xyz*blocked(origin,bounce,d.lighting.y>2.5?23:12 RAY_PASS);
    }
    result.indirect=SHUFFLE(incoming,donor);
    float4 gloss=float4(0,0,0,0);
    if(active && spec && (!coarse || donor==lane)) {
        float3 glossy=reflect(-view,n);
        glossy=normalize(blend(glossy,cosineRay(glossy,randomPair(pixel,4,d)),m.rough*m.rough));
        gloss=integrate(origin,glossy,pixel+18.3f,path && d.trace.y>1.5?3:path?2:1 RAY_PASS);
        gloss.xyz-=environment(glossy,d);
    }
    float4 reflected=SHUFFLE(gloss,coarse?donor:lane);
    result.reflection=reflected.xyz;result.hitDistance=reflected.w;result.sun=sun;
    return result;
}
