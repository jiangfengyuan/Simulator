// Vendor reconstructions receive unfiltered linear radiance and their
// own motion / material inputs. This filter only runs in the local resolve.
#ifdef __METAL_VERSION__
#define FILTER_INPUTS ,texture2d<float> radiance,texture2d<uint,access::read> faces
#define FETCH_ID(loc) faces.read(uint2(loc)).x
#define FETCH_RGB(loc) radiance.read(uint2(loc))
#else
#define FILTER_INPUTS
#define FETCH_ID(loc) visibilityMap.Load(int3(loc,0)).x
#define FETCH_RGB(loc) radiance.Load(int3(loc,0))
#endif
float3 pathFilter(float2 at,float3 c,CONST d FILTER_INPUTS) {
    // Never average paths across a triangle edge. The spare alpha of the
    // local HDR input carries roughness to protect sharp reflections.
    int2 hi=int2(d.size.xy)-int2(1,1);
    int2 q=clamp(int2(at*d.size.xy),int2(0,0),hi);
    uint key=FETCH_ID(q);
    float4 centre=FETCH_RGB(q);
    if(!key || centre.w<.205f) return c;
    float3 sum=centre.xyz*2.0f;
    float norm=2.0f;
    float3 luma=float3(.2126f,.7152f,.0722f);
    for(int i=0;i<8;++i) {
        int k=i>=4?i+1:i;
        int2 delta=int2(k%3-1,k/3-1);
        int2 p=clamp(q+delta,int2(0,0),hi);
        float nearWeight=(abs(delta.x)+abs(delta.y)==1)?1.0f:.7f;
        float3 sampleRGB=FETCH_RGB(p).xyz;
        float alignment=abs(dot(sampleRGB-centre.xyz,luma));
        float weight=FETCH_ID(p)==key?nearWeight/(1.0f+alignment):0.0f;
        sum+=weight*sampleRGB;
        norm+=weight;
    }
    float amount=smoothstep(.205f,.54f,centre.w)*(d.lens.w>.5f?.89f:.76f);
    return blend(c,sum/norm,amount);
}
#undef FILTER_INPUTS
#undef FETCH_ID
#undef FETCH_RGB
