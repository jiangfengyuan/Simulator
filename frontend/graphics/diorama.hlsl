#include "materials.h"

cbuffer Globals : register(b0) {Uniforms d;}
Texture2D<float4> proof : register(t10);
Texture2D<uint2> visibilityMap : register(t11);
Texture2D<float> glyph : register(t0);
Texture2D<float> shadowMap : register(t1);
Texture2D<float4> radiance : register(t2);
Texture2D<float> depthMap : register(t3);
Texture2D<float2> vectors : register(t4);
Texture2D<float4> previous : register(t5);
Texture2D<float4> resolved : register(t6);
SamplerState linearClamp : register(s0);
SamplerComparisonState shadowSample : register(s1);
SamplerState nearest : register(s2);

struct TextInput {float2 xy : POSITION;float4 colour : COLOR;float2 uv : TEXCOORD;};
struct Overlay {float4 p : SV_POSITION;float4 c : COLOR;float2 uv : TEXCOORD;};
Overlay hudVS(TextInput a) {
    Overlay o;
    o.p=float4(a.xy*d.layout.xy+d.layout.zw,0,1);
    o.c=a.colour;o.uv=a.uv;
    return o;
}
float4 hudPS(Overlay a) : SV_TARGET {
    if(a.uv.x>1.5) return float4(proof.SampleLevel(linearClamp,a.uv-float2(2,0),0).rgb,1);
    if(a.uv.x>0) a.c.a*=glyph.SampleLevel(linearClamp,a.uv,0);
    return a.c;
}

struct Corner {float4 p : SV_POSITION;float2 uv : TEXCOORD;};
Corner planeVS(uint vertex : SV_VertexID) {
    Corner o;
    o.uv=float2((vertex<<1)&2,vertex&2);
    o.p=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);
    return o;
}
struct Model {float3 p:POSITION;float3 n:NORMAL;uint colour:COLOR;uint tag:TEXCOORD;};
struct Fragment {
    float4 p:SV_POSITION;
    float3 n:NORMAL;
    float3 w:TEXCOORD0;
    nointerpolation uint colour:COLOR;
    nointerpolation uint tag:TEXCOORD1;
    float2 velocity:TEXCOORD2;
};
Fragment buildingVS(Model a) {
    Fragment o;
    o.w=motionAt(a.p,a.tag,d.world.x);
    o.p=cameraPos(o.w,d);
    float3 old=motionAt(a.p,a.tag,d.world.y);
    o.velocity=(projectUV(old,d.oldCamera)-projectUV(o.w,d.camera))*d.size.xy;
    o.n=a.n;o.colour=a.colour;o.tag=a.tag;
    return o;
}
// Keep the exact interpolated normal on foliage and round surfaces. A
// triangle ID addresses the shared model, so only one visible sample ever
// pays for the BSDF and secondary rays, independent of overdraw.
uint2 visibilityPS(Fragment f,uint primitive:SV_PrimitiveID):SV_TARGET {
    return uint2(primitive+1,encodeNormal(f.n));
}
float4 shadowVS(Model a):SV_POSITION {
    return sunPos(motionAt(a.p,a.tag,d.world.x),d);
}
float visibility(float3 p,float3 n) {
    float texel=1.0/d.player.w;
    float4 at=sunPos(p+n*d.player.z*texel*2.05,d);
    if(any(abs(at.xy)>.998)) return 1;
    float2 uv=at.xy*float2(.5,-.5)+.5;
    if(d.lighting.x<1.5) return shadowMap.SampleCmpLevelZero(shadowSample,uv,at.z-.000084);
    float sum=0;
    [unroll] for(int i=-1;i<=1;++i) [unroll] for(int j=-1;j<=1;++j)
        sum+=shadowMap.SampleCmpLevelZero(shadowSample,uv+float2(i,j)*texel*(d.lighting.x>2.5?1.18:.71),at.z-.000084);
    return sum/9;
}

ByteAddressBuffer vertices : register(t8);
ByteAddressBuffer indices : register(t9);
#ifdef RAY_QUERY
RaytracingAccelerationStructure scene : register(t7);
#include "transport.h"
#include "bounce.h"
struct Primary {
    uint2 id:SV_TARGET;
    float depth:SV_Depth;
};
Primary primaryPS(Corner f) {
    Primary a;
    Hit h=closest(cameraPoint(f.uv,0,d),-eyeDirection(),7200,true);
    a.id=h.distance>0?uint2(h.primitive+1,encodeNormal(h.n)):uint2(0,0);
    a.depth=h.distance>0?h.distance/7200.0:1.0;
    return a;
}
#endif

struct Pixel {
    float4 colour:SV_TARGET0;
    float2 motion:SV_TARGET1;
#ifdef GUIDES
    float4 diffuse:SV_TARGET2;
    float4 specular:SV_TARGET3;
    float4 normal:SV_TARGET4;
    float distance:SV_TARGET5;
#endif
};
#if !defined(RAY_QUERY) && !defined(OPAQUE_ONLY)
Pixel buildingPS(Fragment f) {
    float3 n=normalize(f.n);
    Finish m=materialAt(f.w,n,f.colour,f.tag,1/(d.camera.z*d.size.x),d);
    float sun=d.sun.w>.001?visibility(f.w,m.n):0;
    Pixel o;
    o.colour=float4(litSurface(m,f.w,sun,0,0,d),1);
    o.motion=f.velocity;
    return o;
}
#else
Pixel tracePS(Corner f) {
    int3 at=int3(f.p.xy,0);
    uint2 sampleID=visibilityMap.Load(at);
    float z=depthMap.Load(at);
    // Helper lanes still have to participate in quad reads along silhouettes.
    // Do not issue a single ray for a quad completely outside the model.
    uint key=sampleID.x;
    Pixel o=(Pixel)0;
#if defined(OPAQUE_ONLY) || defined(CAMERA_ONLY)
    if(!key) return o;
#else
    if((key|QuadReadAcrossX(key)|QuadReadAcrossY(key)|QuadReadAcrossDiagonal(key))==0) return o;
#endif
    uint index=indices.Load((max(1u,key)-1)*12);
    uint2 data=vertices.Load2(index*32+24);
    float3 world=cameraPoint(f.uv,z,d);
    float3 n=decodeNormal(sampleID.y);
    float footprint=1/(d.camera.z*d.size.x);
    Finish m=materialAt(world,n,data.x,data.y,footprint,d);
#ifdef OPAQUE_ONLY
    float sun=d.sun.w>.001?visibility(world,m.n):0;
    o.colour=float4(litSurface(m,world,sun,0,0,d),1);
#else
    bool active=key!=0;
    float hitDistance=0;
    // Keep the experimental camera integrator out of the register budget
    // of the everyday hybrid shader. RR shares its guide export variant.
#if defined(CAMERA_ONLY)
    const bool fromCamera=true;
#elif defined(HYBRID_ONLY)
    const bool fromCamera=false;
#else
    bool fromCamera=d.samples.w>.5;
#endif
    if(fromCamera) {
        if(!active) return o;
        float4 full=cameraSamples(m,world,f.p.xy);
        o.colour=float4(full.xyz,d.passInfo.y==1?m.rough:1);hitDistance=full.w;
    } else {
        float sun=(active && d.sun.w>.001 && d.lighting.x<1.5)?visibility(world,m.n):0;
        Irradiance light=traceLighting(m,world,f.p.xy,active,key,data.x,footprint,sun);
        if(!active) return o;
        float3 rgb=litSurface(m,world,light.sun,light.indirect,light.reflection,d);
        if(d.historyInfo.w>.5) rgb+=localLight(m,world,eyeDirection(),randomPair(f.p.xy,15,d));
        o.colour=float4(rgb,1);hitDistance=light.hitDistance;
    }
#endif
    float3 old=world;
    if((data.y&0xff00u)!=0) old+=motionAt(0,data.y,d.world.y)-motionAt(0,data.y,d.world.x);
    o.motion=(projectUV(old,d.oldCamera)-projectUV(world,d.camera))*d.size.xy;
#ifdef GUIDES
    o.diffuse=float4(m.base*(1-m.metal),1);
    float3 f0=specularF0(m);
    o.specular=float4(f0+(1-f0)*pow(1-saturate(dot(m.n,eyeDirection())),5.0),1);
    o.normal=float4(m.n,m.rough);
    o.distance=hitDistance;
#endif
    return o;
}
#endif

float contact(float2 uv,float z) {
    if(z>=.99) return 1;
    float sum=0;
    float scale=max(.4,d.size.x*d.camera.z);
    [unroll] for(int i=0;i<8;++i) {
        float a=i*2.39996;
        float2 offset=float2(cos(a),sin(a))*(2.0+i*1.31)*scale;
        float other=depthMap.SampleLevel(nearest,uv+offset/d.size.xy,0);
        float delta=(z-other)*7200.0;
        sum+=smoothstep(.4,5.0,delta)*(1.0-smoothstep(12.0,41.0,delta));
    }
    return saturate(1.0-sum*(d.lighting.z>2.5?.054:.032));
}

#include "reconstruct.h"
float4 resolvePS(Corner f):SV_TARGET {
    float2 uv=f.uv;
    float2 at=uv+d.temporal.xy/d.size.xy;
    float depth=depthMap.SampleLevel(nearest,at,0);
    if(depth>=.9999) return float4(background(uv,d),1);
    float3 c=radiance.SampleLevel(linearClamp,at,0).rgb;
    if(d.samples.w>.5) c=pathFilter(at,c,d);
    float2 velocity=vectors.SampleLevel(nearest,at,0);
    float2 last=uv+velocity/d.size.xy;
    float4 old=previous.SampleLevel(linearClamp,last,0);
    float occlusion=(d.samples.w>.5 || d.lighting.z<1.5)?1:contact(at,depth);
    float3 lo=c,hi=c;
    [unroll] for(int i=0;i<4;++i) {
        float2 dir=i<2?float2(i*2-1,0):float2(0,i*2-5);
        float3 around=radiance.SampleLevel(linearClamp,at+dir/d.size.xy,0).rgb;
        lo=min(lo,around);hi=max(hi,around);
    }
    float3 margin=(hi-lo)*.15+.015;
    if(d.quality.z>2.5) margin+=d.samples.w>.5?.44:.13;
    float3 history=clamp(old.rgb,lo*occlusion-margin,hi*occlusion+margin);
    float weight=historyWeight(velocity,abs(old.w-depth),d);
    if(any(last<=0) || any(last>=1)) weight=0;
    if(weight==0) return float4(c*occlusion,depth);
    return float4(lerp(c*occlusion,history,weight),depth);
}
float4 finishPS(Corner f):SV_TARGET {
#define fetchColour(coord) resolved.SampleLevel(linearClamp,coord,0).rgb
#define fetchVelocity(coord) vectors.SampleLevel(nearest,coord,0).xy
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
