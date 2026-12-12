struct TextInput {packed_float2 xy;packed_float4 colour;packed_float2 uv;};
struct Overlay {float4 p [[position]];float4 colour;float2 uv;};
vertex Overlay hudVS(uint id [[vertex_id]],device const TextInput* vertices [[buffer(0)]],
                     constant Uniforms& d [[buffer(1)]]) {
    auto v=vertices[id];
    return {float4(float2(v.xy)*d.layout.xy+d.layout.zw,0,1),float4(v.colour),float2(v.uv)};
}
constexpr sampler bilinear(coord::normalized,address::clamp_to_edge,filter::linear);
constexpr sampler nearestTap(coord::normalized,address::clamp_to_edge,filter::nearest);
fragment float4 hudPS(Overlay a [[stage_in]],texture2d<float> glyph [[texture(0)]],
                      texture2d<float> proof [[texture(10)]]) {
    if(a.uv.x>1.5) return float4(proof.sample(bilinear,a.uv-float2(2,0)).rgb,1);
    return float4(a.colour.rgb,a.colour.a*(a.uv.x>0?glyph.sample(bilinear,a.uv).r:1.0f));
}
struct Corner {float4 p [[position]];float2 uv;};
vertex Corner planeVS(uint id [[vertex_id]]) {
    float2 uv=float2((id<<1)&2,id&2);
    return {float4(uv*float2(2,-2)+float2(-1,1),0,1),uv};
}
struct Model {packed_float3 p,n;uint colour,tag;};
struct Fragment {
    float4 p [[position]];float3 n,w;
    uint colour [[flat]];uint tag [[flat]];
    float2 velocity;
};
vertex Fragment buildingVS(uint id [[vertex_id]],device const Model* vertices [[buffer(0)]],
                           constant Uniforms& d [[buffer(1)]]) {
    auto a=vertices[id];
    float3 p=motionAt(float3(a.p),a.tag,d.world.x),old=motionAt(float3(a.p),a.tag,d.world.y);
    float2 mv=(projectUV(old,d.oldCamera)-projectUV(p,d.camera))*d.size.xy;
    return {cameraPos(p,d),float3(a.n),p,a.colour,a.tag,mv};
}
vertex float4 shadowVS(uint id [[vertex_id]],device const Model* vertices [[buffer(0)]],
                       constant Uniforms& d [[buffer(1)]]) {
    auto a=vertices[id];
    return sunPos(motionAt(float3(a.p),a.tag,d.world.x),d);
}
float visibility(float3 p,float3 n,depth2d<float> image,constant Uniforms& d) {
    constexpr sampler test(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::less_equal);
    float texel=1.0/d.player.w;
    float4 at=sunPos(p+n*d.player.z*texel*2.05,d);
    if(any(abs(at.xy)>.998f)) return 1;
    float2 uv=at.xy*float2(.5,-.5)+.5;
    if(d.lighting.x<1.5) return image.sample_compare(test,uv,at.z-.000084);
    float sum=0;
    for(int i=-1;i<=1;++i) for(int j=-1;j<=1;++j)
        sum+=image.sample_compare(test,uv+float2(i,j)*texel*(d.lighting.x>2.5?1.18:.71),at.z-.000084);
    return sum/9;
}

struct Pixel {float4 colour [[color(0)]];float2 motion [[color(1)]];};
fragment Pixel buildingPS(Fragment f [[stage_in]],depth2d<float> shadows [[texture(1)]],
                          constant Uniforms& d [[buffer(1)]]) {
    Finish m=materialAt(f.w,normalize(f.n),f.colour,f.tag,1.0/(d.camera.z*d.size.x),d);
    float sun=visibility(f.w,m.n,shadows,d);
    return {float4(litSurface(m,f.w,sun,float3(0),float3(0),d),1),f.velocity};
}
#ifdef MIMI_METAL_RAYS
#include <metal_raytracing>
using namespace metal::raytracing;
float3 sampleHemisphere(float3 n,float2 xy) {
    float3 a=normalize(cross(n,abs(n.z)<.98?float3(0,0,1):float3(0,1,0)));
    float3 b=cross(n,a);
    float r=sqrt(xy.x),phi=6.2831853*xy.y;
    return normalize(a*(r*cos(phi))+b*(r*sin(phi))+n*sqrt(1-xy.x));
}
bool occluded(primitive_acceleration_structure geometry,float3 p,float3 dir,float range) {
    intersector<triangle_data> query;
    query.accept_any_intersection(true);
    ray probe(p,dir,.061,range);
    return query.intersect(probe,geometry).type!=intersection_type::none;
}
float3 indirectLight(primitive_acceleration_structure geometry,device const Model* vertices,
                     device const uint* indices,float3 origin,float3 dir,int bounces,
                     float2 seed,constant Uniforms& d) {
    float3 value=float3(0),weight=float3(1);
    intersector<triangle_data> query;
    for(int i=0;i<bounces;++i) {
        ray probe(origin,dir,.061,d.trace.w<1.5?280.0f:(d.trace.w<2.5?850.0f:1800.0f));
        auto hit=query.intersect(probe,geometry);
        if(hit.type==intersection_type::none) {
            value+=environment(dir,d)*weight;break;
        }
        auto model=vertices[indices[hit.primitive_id*3]];
        float3 n=normalize(float3(model.n));
        if(dot(n,dir)>0) n=-n;
        float3 base=rgbOf(model.colour);
        origin+=dir*hit.distance+n*.157;
        float nl=saturate(dot(n,d.sun.xyz));
        float sun=nl>0 && d.sun.w>.001 && !occluded(geometry,origin,d.sun.xyz,1170)?1.0:0.0;
        float light=(model.colour>>24)==10u?2.2:((model.colour>>24)==15u?1.5:0.0);
        value+=weight*base*(light+sunColour(d)*(nl*sun*d.sun.w*1.33)+.082*d.sky.xyz);
        weight*=base*.72;
        if(max(weight.r,max(weight.g,weight.b))<.023) break;
        dir=sampleHemisphere(n,float2(hash1(seed+i*17.7),hash1(seed.yx-i*4.1)));
    }
    return min(float3(3),value);
}
fragment Pixel tracePS(Fragment f [[stage_in]],depth2d<float> shadows [[texture(1)]],
        constant Uniforms& d [[buffer(1)]],primitive_acceleration_structure geometry [[buffer(2)]],
        device const Model* vertices [[buffer(3)]],device const uint* indices [[buffer(4)]]) {
    Finish m=materialAt(f.w,normalize(f.n),f.colour,f.tag,1.0/(d.camera.z*d.size.x),d);
    float3 n=m.n;
    float3 origin=f.w+n*.18;
    float2 uv=f.p.xy+float2(d.quality.w*12.81,7.87);
    float3 bounce=sampleHemisphere(n,float2(hash1(uv),hash1(uv.yx-13.27)));
    float3 sunDir=normalize(d.sun.xyz+bounce*.03);
    float vis=visibility(f.w,m.n,shadows,d);
    if(d.sun.w>.001 && d.lighting.x>1.5 && dot(n,sunDir)>0 && occluded(geometry,origin,sunDir,1490)) vis=0;
    float3 indirect=float3(0),reflection=float3(0);
    const bool path=d.quality.z>2.5;
    if(path) indirect=indirectLight(geometry,vertices,indices,origin,bounce,int(d.samples.y),uv,d)*.43-.135*d.sky.xyz;
    else if(d.lighting.y>1.5 && occluded(geometry,origin,bounce,d.lighting.y>2.5?23:12)) indirect=-.178*d.sky.xyz;
    if(m.rough<(.16+.17*d.trace.z) && d.quality.y>.5) {
        float3 r=normalize(reflect(-eyeDirection(),n)+bounce*m.rough*m.rough);
        reflection=indirectLight(geometry,vertices,indices,origin,r,path && d.trace.y>1.5?3:path?2:1,uv,d)-environment(r,d);
    }
    return {float4(litSurface(m,f.w,vis,indirect,reflection,d),1),f.velocity};
}
#endif

fragment float4 resolvePS(Corner f [[stage_in]],constant Uniforms& d [[buffer(1)]],
        texture2d<float> image [[texture(2)]],depth2d<float> depth [[texture(3)]],
        texture2d<float> velocity [[texture(4)]],texture2d<float> history [[texture(5)]]) {
    float2 at=f.uv+d.temporal.xy/d.size.xy;
    float z=depth.sample(nearestTap,at);
    if(z>=.9999) return float4(background(f.uv,d),1);
    float3 c=image.sample(bilinear,at).rgb;
    float sum=0;
    for(int i=0;i<8;++i) {
        float a=i*2.39996;
        float2 offset=float2(cos(a),sin(a))*(2.0f+i*1.31f)*max(.4f,d.size.x*d.camera.z);
        float other=depth.sample(nearestTap,at+offset/d.size.xy);
        float delta=(z-other)*7200.0;
        sum+=smoothstep(.4f,5.0f,delta)*(1.0-smoothstep(12.0f,41.0f,delta));
    }
    float ao=d.lighting.z<1.5?1.0:1-sum*(d.lighting.z>2.5?.054:.032);
    float2 mv=velocity.sample(nearestTap,at).xy;
    float2 last=f.uv+mv/d.size.xy;
    if(d.passInfo.x>.5 || any(last<=0.0f) || any(last>=1.0f)) return float4(c*ao,z);
    float4 prev=history.sample(bilinear,last);
    float3 lo=c,hi=c;
    for(int i=0;i<4;++i) {
        float2 dir=i<2?float2(i*2-1,0):float2(0,i*2-5);
        float3 around=image.sample(bilinear,at+dir/d.size.xy).rgb;
        lo=min(lo,around);hi=max(hi,around);
    }
    float3 margin=(hi-lo)*.15+.015+(d.quality.z>2.5?.13:0.0);
    float weight=historyWeight(mv,abs(prev.w-z),d);
    return float4(mix(c*ao,clamp(prev.rgb,lo*ao-margin,hi*ao+margin),weight),z);
}
fragment float4 finishPS(Corner f [[stage_in]],constant Uniforms& d [[buffer(1)]],
                          texture2d<float> scene [[texture(6)]],texture2d<float> vectors [[texture(4)]]) {
#define fetchColour(coord) scene.sample(bilinear,coord).rgb
#define fetchVelocity(coord) vectors.sample(nearestTap,coord).xy
    float2 uv=f.uv;
    float3 c=fetchColour(uv);
    if(d.grade.w>0) {
        float3 nearC=float3(0,0,0);
        for(int i=0;i<4;++i) {
            float2 dir=i<2?float2(i*2-1,0):float2(0,i*2-5);
            nearC+=fetchColour(uv+dir/d.size.zw);
        }
        c+=clamp(c-.25*nearC,float3(-.23,-.23,-.23),float3(.23,.23,.23))*d.grade.w;
    }
    if(d.grade.z>.5 || d.lens.y>.5) {
        float3 soft=float3(0,0,0),glow=float3(0,0,0);
        float dist=smoothstep(.16f,.52f,abs(uv.y-.53f));
        float spread=max(1.0f,d.size.w/900.0f);
        for(int i=0;i<8;++i) {
            float a=i*2.39996;
            float2 dir=float2(cos(a),sin(a))*(.37+i*.13);
            if(d.lens.y>.5) soft+=fetchColour(uv+dir*spread*d.lens.y*2.4*dist/d.size.zw);
            if(d.grade.z>.5) {
                float3 tap=fetchColour(uv+dir*spread*4.3/d.size.zw);
                glow+=max(float3(0,0,0),tap-1.08);
            }
        }
        if(d.lens.y>.5) c=blend(c,soft*.125,dist*.82);
        c+=glow*(.013*d.grade.z);
    }
    if(d.lens.z>.5) {
        float2 speed=fetchVelocity(uv)/d.size.xy;
        speed*=min(.28*d.lens.z,.014/(length(speed)+.00001));
        c=c*.42+(fetchColour(uv+speed*.5)+fetchColour(uv-speed*.5))*.29;
    }
    return float4(postColour(uv,c,d),1);
}
#undef fetchColour
#undef fetchVelocity
