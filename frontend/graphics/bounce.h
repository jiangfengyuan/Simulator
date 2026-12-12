// Hardware inline ray queries. The primary hit is exact raster geometry.
// A cosine-weighted diffuse path and a glossy path sample the same mesh.
float3 cosineRay(float3 n,float2 u) {
    float3 a=normalize(cross(n,abs(n.z)<.98?float3(0,0,1):float3(0,1,0)));
    float3 b=cross(n,a);
    float r=sqrt(u.x),phi=6.2831853*u.y;
    return normalize(a*(r*cos(phi))+b*(r*sin(phi))+n*sqrt(1-u.x));
}
float2 randomPair(float2 pixel,float stepIndex) {
    float2 offset=float2(d.quality.w*13.03,stepIndex*29.41);
    return float2(hash1(pixel+offset),hash1(pixel.yx-offset+4.789));
}
float blocked(float3 pos,float3 dir,float range) {
    RayDesc ray;
    ray.Origin=pos;ray.TMin=.055;ray.TMax=range;ray.Direction=dir;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE> query;
    query.TraceRayInline(scene,RAY_FLAG_NONE,255,ray);
    while(query.Proceed()) {}
    return query.CommittedStatus()==COMMITTED_TRIANGLE_HIT?1:0;
}
float3 integrate(float3 origin,float3 dir,float2 pixel,int bounces,out float hitDistance) {
    hitDistance=0;
    float3 value=0,throughput=1;
    [loop] for(int i=0;i<bounces;++i) {
        RayDesc ray;
        ray.Origin=origin;ray.TMin=.061;ray.TMax=d.trace.w<1.5?280:(d.trace.w<2.5?850:1800);ray.Direction=dir;
        RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
        q.TraceRayInline(scene,RAY_FLAG_NONE,255,ray);
        while(q.Proceed()) {}
        if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT) {
            value+=environment(dir,d)*throughput;
            break;
        }
        if(i==0) hitDistance=q.CommittedRayT();
        uint index=indices.Load((q.CommittedPrimitiveIndex()+q.CommittedInstanceID())*12);
        uint offset=index*32;
        float3 n=normalize(asfloat(vertices.Load3(offset+12)));
        if(dot(n,dir)>0) n=-n;
        uint packed=vertices.Load(offset+24);
        float3 colour=rgbOf(packed);
        float3 hit=origin+dir*q.CommittedRayT();
        float3 local=hit+n*.157;
        float nl=saturate(dot(n,d.sun.xyz));
        float sun=nl>0 && d.sun.w>.001?1-blocked(local,d.sun.xyz,1170):0;
        float light=(packed>>24)==10u?2.2:((packed>>24)==15u?1.5:0);
        float3 next=colour*(light+sunColour(d)*(nl*sun*d.sun.w*1.33)+.082*d.sky.xyz);
        value+=throughput*next;
        throughput*=colour*.72;
        if(max(throughput.r,max(throughput.g,throughput.b))<.023) break;
        origin=local;
        dir=cosineRay(n,randomPair(pixel+43.1,i+6.0));
    }
    return min(float3(3,3,3),value);
}
// Rotate donors across each 2x2 quad. A sample can only cross a triangle
// boundary on a continuous plane of the same material. Different gloss
// classes, thin geometry, silhouettes and depth breaks always trace locally.
void traceLighting(Finish m,float3 p,float2 pixel,bool active,uint key,uint code,float footprint,
                   inout float sun,out float3 indirect,out float3 reflection,out float hitDistance) {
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
        uint otherKey=QuadReadLaneAt(key,src);
        uint otherCode=QuadReadLaneAt(code,src);
        uint kind=spec?(coarse?2u:1u):0u;
        uint otherKind=QuadReadLaneAt(kind,src);
        float3 dp=p-QuadReadLaneAt(p,src);
        float3 otherNormal=QuadReadLaneAt(n,src);
        bool continuous=code==otherCode && dot(n,otherNormal)>.998 &&
            abs(dot(dp,n))<max(.022,footprint*.126) && dot(dp,dp)<footprint*footprint*18;
        if(active && otherKey && kind==otherKind && (key==otherKey || continuous)) donor=src;
    }
    if(active && d.sun.w>.001 && d.lighting.x>1.5 && dot(n,d.sun.xyz)>0) {
        float3 light=d.sun.xyz;
        if(d.lighting.x>2.5) light=normalize(light+cosineRay(light,randomPair(pixel,1))*(path?.036:.012));
        sun=1-blocked(origin,light,1680);
    }
    float3 incoming=0;
    if(active && donor==lane && (path || d.lighting.y>1.5)) {
        float3 bounce=cosineRay(n,randomPair(pixel,2));
        float diffuseHit;
        if(path) incoming=integrate(origin,bounce,pixel,int(d.samples.y),diffuseHit)*.43-.135*d.sky.xyz;
        else incoming=-.178*d.sky.xyz*blocked(origin,bounce,d.lighting.y>2.5?23:12);
    }
    indirect=QuadReadLaneAt(incoming,donor);
    float4 gloss=0;
    if(active && spec && (!coarse || donor==lane)) {
        float3 glossy=reflect(-view,n);
        glossy=normalize(lerp(glossy,cosineRay(glossy,randomPair(pixel,4)),m.rough*m.rough));
        float specularHit;
        gloss.xyz=integrate(origin,glossy,pixel+18.3,path && d.trace.y>1.5?3:path?2:1,specularHit)-environment(glossy,d);
        gloss.w=specularHit;
    }
    float4 result=QuadReadLaneAt(gloss,coarse?donor:lane);
    reflection=result.xyz;hitDistance=result.w;
}
