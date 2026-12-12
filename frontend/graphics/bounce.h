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
        ray.Origin=origin;ray.TMin=.061;ray.TMax=1430;ray.Direction=dir;
        RayQuery<RAY_FLAG_FORCE_OPAQUE> q;
        q.TraceRayInline(scene,RAY_FLAG_NONE,255,ray);
        while(q.Proceed()) {}
        if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT) {
            value+=environment(dir,d)*throughput;
            break;
        }
        if(i==0) hitDistance=q.CommittedRayT();
        uint index=indices.Load(q.CommittedPrimitiveIndex()*12);
        uint offset=index*32;
        float3 n=normalize(asfloat(vertices.Load3(offset+12)));
        if(dot(n,dir)>0) n=-n;
        uint packed=vertices.Load(offset+24);
        float3 colour=rgbOf(packed);
        float3 hit=origin+dir*q.CommittedRayT();
        float3 local=hit+n*.157;
        float nl=saturate(dot(n,d.sun.xyz));
        float sun=nl>0?1-blocked(local,d.sun.xyz,1170):0;
        float light=(packed>>24)==10u?2.2:((packed>>24)==15u?1.5:0);
        float3 next=colour*(light+sunColour(d)*(nl*sun*d.sun.w*1.33)+.082*d.sky.xyz);
        value+=throughput*next;
        throughput*=colour*.72;
        origin=local;
        dir=cosineRay(n,randomPair(pixel+43.1,i+6.0));
    }
    return min(float3(3,3,3),value);
}
void traceLighting(Finish m,float3 p,float2 pixel,inout float sun,out float3 indirect,out float3 reflection,out float hitDistance) {
    hitDistance=0;
    float diffuseHit;
    const bool path=d.quality.z>2.5;
    float3 n=m.n;
    float3 origin=p+n*.182;
    float3 view=eyeDirection();
    float2 a=randomPair(pixel,1);
    float3 shadowDir=normalize(d.sun.xyz+cosineRay(d.sun.xyz,a)*(path?.036:.009));
    if(dot(n,d.sun.xyz)>0)
        sun=min(sun+.17,1-blocked(origin,shadowDir,1490));
    float3 bounce=cosineRay(n,randomPair(pixel,2));
    if(path)
        indirect=integrate(origin,bounce,pixel,3,diffuseHit)*.43-.135*d.sky.xyz;
    else
        indirect=-.178*d.sky.xyz*blocked(origin,bounce,23);
    reflection=0;
    if(m.rough<.5 && d.quality.y>.5) {
        float3 glossy=reflect(-view,n);
        glossy=normalize(lerp(glossy,cosineRay(glossy,randomPair(pixel,4)),m.rough*m.rough));
        reflection=integrate(origin,glossy,pixel+18.3,path?2:1,hitDistance)-environment(glossy,d);
    }
}
