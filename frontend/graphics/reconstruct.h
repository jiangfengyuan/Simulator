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
    float3 sum=float3(0,0,0);
    float norm=0.0f,peak=0.0f,peers=0.0f;
    float3 luma=float3(.2126f,.7152f,.0722f);
    for(int i=0;i<8;++i) {
        int k=i>=4?i+1:i;
        int2 delta=int2(k%3-1,k/3-1);
        int2 p=clamp(q+delta,int2(0,0),hi);
        float nearWeight=(abs(delta.x)+abs(delta.y)==1)?1.0f:.7f;
        if(FETCH_ID(p)!=key) continue;
        float3 sampleRGB=FETCH_RGB(p).xyz;
        float intensity=dot(sampleRGB,luma);
        peak=max(peak,intensity);
        peers+=1.0f;
        float alignment=abs(dot(sampleRGB-centre.xyz,luma));
        float weight=nearWeight/(1.0f+alignment);
        sum+=weight*sampleRGB;
        norm+=weight;
    }
    if(peers<2.0f) return c;
    // A single high-energy path can otherwise contaminate hundreds of
    // stationary frames. Limit only isolated peaks with sufficient support
    // on the same rough surface. Preserve the hue and all smooth highlights.
    float rough=smoothstep(.205f,.48f,centre.w);
    float ceiling=peak*1.75f+.075f;
    float k=peers>=4.0f?rough:0.0f;
    float3 safe=centre.xyz*blend(1.0f,min(1.0f,ceiling/max(.0001f,dot(centre.xyz,luma))),k);
    float amount=rough*(d.lens.w>.5f?.90f:.81f);
    return blend(c,(sum+safe*2.0f)/(norm+2.0f),amount);
}
#undef FILTER_INPUTS
#undef FETCH_ID
#undef FETCH_RGB
