// Experimental camera paths. The first intersection comes from camera rays.
// At every visible vertex sample the solar disc and a local emitter. Continue
// the path with a diffuse / GGX mixture using the combined solid-angle PDF.
float4 cameraPath(Finish m,float3 position,float2 pixel RAY_ARGS) {
    float3 v=eyeDirection();
    float3 energy=float3(1,1,1);
    float3 sum=float3(0,0,0);
    float specularDistance=0;
    float3 p=position;
    UNROLL_PATH for(int i=0;i<=int(d.samples.y);++i) {
        float3 n=m.n;
        if(dot(v,n)<0) {n=-n;m.n=n;}
        float3 origin=p+n*.115f;
        float2 seed=pixel+float2(7.89f,27.43f)*float(i);
        float3 next=m.emit;
        if(d.sun.w>.001f && dot(n,d.sun.xyz)>-.016f) {
            float3 sun=normalize(d.sun.xyz+cosineRay(d.sun.xyz,randomPair(seed,11,d))*.018f);
            if(dot(n,sun)>0 && blocked(origin,sun,2400 RAY_PASS)<.5f)
                next+=sunColour(d)*directLight(m,v,sun)*(3.92f*d.sun.w);
        }
        if(d.historyInfo.w>.5) next+=localLight(m,p,v,randomPair(seed,12,d) RAY_PASS);
        sum+=energy*next;
        if(i>=int(d.samples.y)) break;
        float3 f0=specularF0(m);
        float nv=saturate(dot(n,v));
        float3 F=f0+(1-f0)*pow(1-nv,5.0f);
        float s=dot(F,float3(.299,.587,.114));
        float b=(1-m.metal)*dot(m.base,float3(.299,.587,.114));
        float probability=clamp(s/(b+s+.0001f),.12f,.92f);
        float2 selectRay=randomPair(seed,13,d),sampleRay=randomPair(seed,14,d);
        float3 dir;
        float a=max(.034f,m.rough*m.rough);
        if(selectRay.x<probability) {
            float h2=a*a*sampleRay.x/max(.00001f,1+(a*a-1)*sampleRay.x);
            float3 micro=cosineRay(n,float2(saturate(h2),sampleRay.y));
            dir=reflect(-v,micro);
        } else dir=cosineRay(n,sampleRay);
        float nl=dot(dir,n);
        if(nl<.0001f) break;
        float3 halfDir=normalize(v+dir);
        float nh=saturate(dot(halfDir,n));
        float vh=max(.0001f,dot(v,halfDir));
        float k=nh*nh*(a*a-1)+1;
        float pdfSpecular=a*a*nh/(3.14159265f*k*k*4*vh);
        float density=blend(nl*.31830989f,pdfSpecular,probability);
        energy*=directLight(m,v,dir)/max(.00001f,density);
        if(i>=1) {
            float survive=clamp(max(energy.r,max(energy.g,energy.b)),.12f,.93f);
            if(selectRay.y>survive) break;
            energy/=survive;
        }
        Hit hit=closest(origin,dir,3200,true RAY_PASS);
        if(hit.distance<=0) {sum+=energy*environment(dir,d);break;}
        if(i==0 && selectRay.x<probability) specularDistance=hit.distance;
        p=origin+dir*hit.distance;
        v=-dir;
        float3 normal=dot(hit.n,v)>0?hit.n:-hit.n;
        m=materialAt(p,normal,hit.code,hit.tag,1.0f/(d.camera.z*d.size.x),d);
    }
    return float4(atmosphere(position,min(sum,float3(16,16,16)),d),specularDistance);
}

// Reuse the full-resolution camera intersection across independent paths.
// Retain the bounce limit and full precision even during camera moves.
float4 cameraSamples(Finish m,float3 p,float2 pixel RAY_ARGS) {
    int paths=d.historyInfo.z>4.5?3:(d.trace.y>1.5 && d.lens.w<.5?2:1);
    float4 c=cameraPath(m,p,pixel RAY_PASS);
    UNROLL_PATH for(int i=1;i<paths;++i) {
        float4 next=cameraPath(m,p,pixel+float2(59.419f,137.045f)*float(i) RAY_PASS);
        c.xyz+=next.xyz;
        if(c.w<=0) c.w=next.w;
    }
    return float4(c.xyz/float(paths),c.w);
}
