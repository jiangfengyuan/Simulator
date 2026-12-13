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
    float sun=d.sun.w>.001?visibility(f.w,m.n,shadows,d):0;
    return {float4(litSurface(m,f.w,sun,float3(0),float3(0),d),1),f.velocity};
}
#ifdef MIMI_METAL_RAYS
#include <metal_raytracing>
using namespace metal::raytracing;
#include "transport.h"
#include "bounce.h"

fragment uint2 visibilityPS(Fragment f [[stage_in]],uint prim [[primitive_id]]) {
    return uint2(prim+1,encodeNormal(f.n));
}
struct Primary {uint2 id [[color(0)]];float depth [[depth(any)]];};
fragment Primary primaryPS(Corner f [[stage_in]],constant Uniforms& d [[buffer(1)]],
        instance_acceleration_structure scene [[buffer(2)]],
        device const Model* vertices [[buffer(3)]],device const uint* indices [[buffer(4)]],
        device const uint* starts [[buffer(5)]]) {
    Hit h=closest(cameraPoint(f.uv,0,d),-eyeDirection(),7200,true RAY_PASS);
    return {h.distance>0?uint2(h.primitive+1,encodeNormal(h.n)):uint2(0),
            h.distance>0?h.distance/7200.0f:1.0f};
}
// Specialize at pipeline creation so the normal hybrid shader never
// allocates the registers used by the exploratory camera integrator.
constant bool cameraTransport [[function_constant(0)]];
fragment Pixel tracePS(Corner f [[stage_in]],depth2d<float> shadows [[texture(1)]],
        constant Uniforms& d [[buffer(1)]],instance_acceleration_structure scene [[buffer(2)]],
        device const Model* vertices [[buffer(3)]],device const uint* indices [[buffer(4)]],
        device const uint* starts [[buffer(5)]],texture2d<uint,access::read> faces [[texture(11)]],
        depth2d<float> depth [[texture(3)]]) {
    uint2 sampleID=faces.read(uint2(f.p.xy)).xy;
    uint key=sampleID.x;
    // Skip the entire quad, never just one of the lanes needed for sharing.
    if(cameraTransport) {
        if(!key) return {float4(0),float2(0)};
    } else if((quad_shuffle(key,ushort(0))|quad_shuffle(key,ushort(1))|
               quad_shuffle(key,ushort(2))|quad_shuffle(key,ushort(3)))==0u) return {float4(0),float2(0)};
    bool active=key!=0u;
    auto a=vertices[indices[(max(1u,key)-1u)*3]];
    float z=depth.sample(nearestTap,f.uv);
    float3 w=cameraPoint(f.uv,z,d);
    float3 n=decodeNormal(sampleID.y);
    float footprint=1.0f/(d.camera.z*d.size.x);
    Finish m=materialAt(w,n,a.colour,a.tag,footprint,d);
    float3 colour;
    if(cameraTransport) {
        colour=cameraSamples(m,w,f.p.xy RAY_PASS).xyz;
    } else {
        float sun=active && d.sun.w>.001 && d.lighting.x<1.5?visibility(w,m.n,shadows,d):0;
        Irradiance light=traceLighting(m,w,f.p.xy,active,key,a.colour,footprint,sun RAY_PASS);
        if(!active) return {float4(0),float2(0)};
        colour=litSurface(m,w,light.sun,light.indirect,light.reflection,d);
        if(d.historyInfo.w>.5) colour+=localLight(m,w,eyeDirection(),randomPair(f.p.xy,15,d) RAY_PASS);
    }
    float3 old=w;
    if((a.tag&0xff00u)!=0) old+=motionAt(float3(0),a.tag,d.world.y)-motionAt(float3(0),a.tag,d.world.x);
    float2 velocity=(projectUV(old,d.oldCamera)-projectUV(w,d.camera))*d.size.xy;
    return {float4(colour,d.passInfo.y==1 && d.samples.w>.5?m.rough:1),velocity};
}
#endif

#include "reconstruct.h"
fragment float4 resolvePS(Corner f [[stage_in]],constant Uniforms& d [[buffer(1)]],
        texture2d<float> image [[texture(2)]],depth2d<float> depth [[texture(3)]],
        texture2d<float> velocity [[texture(4)]],texture2d<float> history [[texture(5)]],
        texture2d<uint,access::read> faces [[texture(11)]]) {
    float2 at=f.uv+d.temporal.xy/d.size.xy;
    float z=depth.sample(nearestTap,at);
    if(z>=.9999) return float4(background(f.uv,d),1);
    float3 c=image.sample(bilinear,at).rgb;
    if(d.samples.w>.5) c=pathFilter(at,c,d,image,faces);
    float sum=0;
    if(d.samples.w<.5 && d.lighting.z>1.5) for(int i=0;i<8;++i) {
        float a=i*2.39996;
        float2 offset=float2(cos(a),sin(a))*(2.0f+i*1.31f)*max(.4f,d.size.x*d.camera.z);
        float other=depth.sample(nearestTap,at+offset/d.size.xy);
        float delta=(z-other)*7200.0;
        sum+=smoothstep(.4f,5.0f,delta)*(1.0-smoothstep(12.0f,41.0f,delta));
    }
    float ao=1-sum*(d.lighting.z>2.5?.054:.032);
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
    float3 margin=(hi-lo)*.15+.015+(d.samples.w>.5?.44:d.quality.z>2.5?.13:0.0);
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
