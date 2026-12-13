// Shared shader math, included from the HLSL entry points and the Metal
// library source. Coordinates are right-handed, +Z is up, screen UV goes down.
#ifdef __METAL_VERSION__
#define CONST constant Uniforms&
#define fract01 fract
#define blend mix
#else
#define CONST Uniforms
#define fract01 frac
#define blend lerp
#endif
struct Uniforms {
    float4 camera,oldCamera,sun,sky,world,quality,size,player,layout,temporal,passInfo;
    float4 trace,samples,lighting,surface,grade,lens,historyInfo;
    float4 sources[12],power[12],dial;
};
struct Finish {
    float3 base;
    float3 emit;
    float3 n;
    float rough,metal,ao,coat;
};

float hash1(float2 xy) {
    float3 a=fract01(xy.xyx*float3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract01((a.x+a.y)*a.z);
}
float noise2(float2 p) {
    float2 a=floor(p), b=fract01(p);
    b=b*b*(3.0-2.0*b);
    return blend(blend(hash1(a),hash1(a+float2(1,0)),b.x),
                 blend(hash1(a+float2(0,1)),hash1(a+float2(1,1)),b.x),b.y);
}
float edgeLine(float p,float width,float scale) {
    float d=abs(fract01(p+.5)-.5);
    return (1.0-smoothstep(width,width+scale,d))*saturate(1.1-scale*4.0);
}
float3 rgbOf(uint colour) {
    float3 x=float3((colour>>16)&255u,(colour>>8)&255u,colour&255u)/255.0;
    return x*x;
}
float3 eyeDirection() {return normalize(float3(1,1,.964));}

float3 motionAt(float3 p,uint tag,float time) {
    int type=int((tag>>8)&255u);
    if(type==0) return p;
    bool car=type<5;
    float period=car?34.0:265.0;
    float by=float((tag>>16)&255u)/256.0;
    float t=fract01(by+time/period);
    float dir=(type%2)==0?1.0:-1.0;
    float span=car?1650.0:875.0;
    float distance=dir*(t-.5)*span;
    if(!car) p.z+=.14*sin(time*8.1+by*37.0);
    if(type==3||type==4||type==7||type==8) p.y+=distance;
    else p.x+=distance;
    return p;
}
float2 projectUV(float3 worldPos,float4 cam) {
    return cam.xy+cam.zw*float2(worldPos.x-worldPos.y,(worldPos.x+worldPos.y)*.482-worldPos.z);
}
float4 cameraPos(float3 p,CONST d) {
    float2 uv=projectUV(p,d.camera)+d.temporal.xy/d.size.xy;
    return float4(uv.x*2.0-1.0,1.0-uv.y*2.0,.5-dot(p,eyeDirection())/7200.0,1);
}
// Inverse of the orthographic projection. Use the same subpixel sample
// for raster depth, motion and ray origins, including while zooming.
float3 cameraPoint(float2 uv,float z,CONST d) {
    float2 local=(uv-d.temporal.xy/d.size.xy-d.camera.xy)/d.camera.zw;
    float3 centre=float3(.5*local.x,-.5*local.x,-local.y);
    float3 v=eyeDirection();
    return centre+v*((.5-z)*7200.0-dot(centre,v));
}
uint encodeNormal(float3 n) {
    n/=max(abs(n.x)+abs(n.y)+abs(n.z),.00001);
    float2 side=float2(n.x>=0?1.0:-1.0,n.y>=0?1.0:-1.0);
    float2 a=n.z<0?(1.0-abs(n.yx))*side:n.xy;
    uint2 u=uint2(saturate(a*.5+.5)*65535.0+.5);
    return u.x|(u.y<<16);
}
float3 decodeNormal(uint packed) {
    float2 a=float2(packed&65535u,packed>>16)*(2.0/65535.0)-1.0;
    float3 n=float3(a,1.0-abs(a.x)-abs(a.y));
    float t=saturate(-n.z);
    n.x+=n.x>=0?-t:t;n.y+=n.y>=0?-t:t;
    return normalize(n);
}
float4 sunPos(float3 p,CONST d) {
    float3 dir=d.sun.xyz,u=normalize(cross(dir,float3(0,0,1))),v=cross(u,dir);
    return float4(dot(u,p)/d.player.z,dot(v,p)/d.player.z,.5-dot(p,dir)*.25/d.player.z,1);
}
float3 environment(float3 dir,CONST d) {
    float h=saturate(dir.z*.84+.14);
    float3 c=blend(float3(1.26,1.03,.81),float3(.31,.59,.85),h)*d.sky.xyz;
    c+=float3(1.12,.81,.44)*(pow(saturate(dot(dir,d.sun.xyz)),48.0)*d.sun.w*2.6);
    return c;
}
float3 sunColour(CONST d) {
    float warm=saturate((.62-d.sun.z)*2.6);
    return blend(float3(1.06,.973,.866),float3(1.32,.592,.231),warm);
}

float3 paneEmission(float3 p,float3 n,CONST d) {
    if(d.player.y>=3.0) {
        // A translucent daylight panel is separate from the window rails.
        float height=saturate((p.z-15)*.025f);
        return d.sky.xyz*(.11f+d.sky.w*(.42f+.84f*height));
    }
    float2 q=float2(abs(n.x)>.62?p.y:p.x,p.z+1)/float2(11,16);
    float2 cell=floor(q);
    float room=hash1(cell);
    float lit=smoothstep(.42f,.56f,room);
    float3 tint=blend(float3(1.65,1.02,.47),float3(.6,1.19,1.51),step(.77f,hash1(cell.yx+21.0f)));
    float strip=smoothstep(.48f,.87f,fract01(q.y));
    return tint*(lit*(.013f+1.54f*(1-d.sky.w))*(.34f+.66f*strip));
}
float3 specularF0(Finish m) {
    // The outer interface of a wet or coated surface reflects before
    // light reaches the aggregate, paint or glass underneath.
    float3 f=blend(float3(.04,.04,.04),m.base,m.metal);
    return f+(1-f)*m.coat;
}

Finish materialAt(float3 p,float3 n,uint code,uint tag,float footprint,CONST d) {
    uint id=code>>24;
    float3 base=rgbOf(code);
    float2 uv=abs(n.z)>.64?p.xy:(abs(n.x)>.62?p.yz:p.xz);
    float2 k=floor(uv*.1);
    float weather=d.world.w,season=d.world.z;
    float night=1-d.sky.w;
    // Procedural surfaces have no mip chain. Integrate their high frequency
    // grain over the projected footprint before applying the normal perturbation.
    float patina=d.surface.x>1.5?noise2(uv*.21):.5;
    float grain=d.surface.x>2.5?hash1(floor(uv*3.8)):.5;
    float fade=d.surface.y<1.5?1.0:saturate(1.7-footprint*(d.surface.y>2.5?2.1:1.3));
    grain=blend(.5,grain,fade);
    if(d.surface.y>2.5) footprint=max(.032,footprint*1.22);
    float fine=(grain-.5)*saturate(1.65-footprint*.47);
    float rough=.68,metal=0,ao=1,coat=0;
    float3 emit=float3(0,0,0);
    base*=.965+.07*patina;
    if(id==19u || id==20u) {
        // The chart is engraved in chart coordinates. Grid and meridians
        // stay attached to the relief when the player pans and zooms.
        float2 xy=float2(p.x-p.y,(p.x+p.y)*.482);
        float2 q=xy/68.0;
        float lines=max(edgeLine(q.x,.0017,footprint*.019),edgeLine(q.y,.0017,footprint*.019));
        float chart=noise2(xy*.015)+.33*noise2(xy*.039);
        float lat=abs(xy.y)/230.0;
        if(id==19u) {
            float wave=.3*sin(xy.y*.184+xy.x*.051+chart*3.0+d.world.x*.2);
            base*=.68+.46*chart+.09*wave;
            base+=float3(.027,.047,.055)*lines;
            emit+=float3(.007,.021,.025)*(.78+.22*chart+.54*lines);
            rough=.77;
        } else {
            float ridge=edgeLine(chart*2.6,.008,footprint*.046);
            float arid=smoothstep(.22,.82,chart)*saturate(.77-lat*.7);
            base=blend(base,float3(.78,.54,.23),arid*.73);
            base*=.76+.31*chart-.147*ridge-.096*lines;
            base=blend(base,float3(.58,.67,.68),smoothstep(.57,1.05,lat)*.69);
            rough=.89;
        }
    } else if(id==21u) {
        // Route endpoints occupy the high tag byte. They never identify a
        // vehicle and don't take part in the city's animation pass.
        uint selected=uint(d.player.x);
        bool active=selected>0u && (selected==((tag>>24)&15u) || selected==(tag>>28));
        float glow=active?1.0:.12;
        emit=base*(glow+.32*(1.0-d.sky.w));
        base*=.55+.43*glow;
        rough=.36;
    } else if(id==1u || id==2u || id==11u || id==12u || id==16u || id==17u) {
        float2 pitch=id==11u?float2(4.8,2.18):(id==16u?float2(10,10):float2(19,11));
        float2 q=uv/pitch;
        if(id==11u) q.x+=floor(q.y)*.5;
        float grout=max(edgeLine(q.x,.011,footprint/pitch.x),edgeLine(q.y,.018,footprint/pitch.y));
        base*=.928+.136*hash1(floor(q))+.066*fine+.12*(patina-.5);
        if(id==11u) base=blend(base,float3(.43,.38,.29),grout*.61);
        else base*=1.0-.24*grout;
        if(id==2u) base*=.9+.13*grain;
        if(id==17u) base*=1.0-.23*pow(abs(sin(uv.x*.18+patina*4)),15.0);
        rough=(id==17u?.22:.77);
    } else if(id==3u || id==18u) {
        metal=id==3u?.68:.26;
        rough=.25+.17*patina+.07*fine;
        base*=1+.14*fine;
    } else if(id==4u || id==23u) {
        float r=hash1(floor((uv+float2(0,1))/float2(11,16)));
        float blinds=edgeLine(uv.y*.77,.09,footprint*.52);
        rough=.115+.073*patina;
        base*=.38+r*.64;
        if(id==4u) {
            emit=paneEmission(p,n,d)*(.97-.21*blinds);
            base*=1-.24*blinds;
            coat=.276;
        } else coat=.21;
        metal=.15;
    } else if(id==22u) {
        coat=.116;
        rough=.143+.045*patina;
        base*=.98+.02*grain;
    } else if(id==5u || id==6u) {
        float variation=.55*(noise2(p.xy*.08)-.5)+.27*fine;
        base*=1+variation;
        if(id==5u && season==2.0 && d.player.y>.5) base*=float3(1.35,.86,.76);
        if(id==6u) {
            float crown=noise2(uv*.57+p.z*.1);
            base*=.71+.66*crown;
            n=normalize(n+float3(fine,crown-.5,patina-.5)*.6);
            emit=base*.19*d.sky.w;
            ao=.68+.3*saturate(n.z);
        }
        rough=.92;
    } else if(id==7u) {
        float2 q=uv*float2(.026,.112);
        float ripple=noise2(q*float2(4,1));
        float stripe=sin(q.y*23.2+ripple*6+patina*1.17);
        float seam=edgeLine(q.y,.012,footprint*.11);
        base*=.86+.23*noise2(q)+.07*stripe+.12*fine-.34*seam;
        rough=.38+.21*patina;
    } else if(id==8u) {
        float grit=noise2(uv*.76);
        float stain=noise2(uv*.07);
        base*=.64+.34*stain+.24*grit+.28*fine;
        rough=.79;
    } else if(id==9u) {
        float t=d.world.x;
        float ripples=sin(uv.x*.4+t)*.039+sin(uv.y*.195-t)*.028;
        float chop=noise2(uv*.4+float2(t*.61,0))-.5;
        n=normalize(n+float3(ripples+.15*chop,ripples-.21*chop,0));
        rough=.16;metal=.15;
        base*=.62+.43*patina;
        emit=base*.25*d.sky.w;
    } else if(id==10u || id==15u) {
        emit=base*(id==10u?.64+3.94*night:1.43);
        rough=.29;
    } else if(id==13u) {
        // The felt and upholstery carry a subtle twill. Fade the weave
        // below pixel size instead of letting it sparkle during a pan.
        float thread=sin((uv.x+uv.y)*8.1f)*sin((uv.x-uv.y)*13.1f);
        float width=d.surface.x>1.5f?saturate(1.12f-footprint*3.4f):0.0f;
        base*=1+.13*fine+.105f*thread*width;
        rough=.91-.038f*width*thread;
    } else if(id==24u) {
        float2 delta=p.yz-float2(-5,44);
        float2 shortArm=d.dial.xy*clamp(dot(delta,d.dial.xy),0.0f,3.99f);
        float2 longArm=d.dial.zw*clamp(dot(delta,d.dial.zw),0.0f,5.63f);
        float edge=min(length(delta-shortArm)-.41f,length(delta-longArm)-.29f);
        base*=.035f+.965f*smoothstep(-.12f,max(.09f,footprint*.48f),edge);
        rough=.68;
    }
    if(d.player.y<3.0 && d.player.y>.5 && id!=9u) {
        bool wet=weather==3.0 || weather==5.0;
        if(wet && n.z>.55) {
            bool pavement=id==8u || id==16u || id==2u || id==1u;
            float cover=0;
            if(pavement) {
                // Pool in broad depressions. Only the dry aggregate carries
                // high-frequency grain. Patches stay fixed while panning.
                float basin=noise2(p.xy*.025f)+.24f*noise2(p.xy*.08f);
                float threshold=weather==3.0?.33f:.485f;
                cover=smoothstep(threshold,threshold+.25f,basin);
                if(id!=8u && id!=16u) cover*=.68f;
                float ripple=(patina-.5f)*cover*(weather==3.0?.038f:.008f);
                n=normalize(n+float3(ripple,-ripple,0));
                base*=.68-.43*cover;
                coat=blend(.055,.32,cover);
                rough=blend(.415f+.095f*patina,.093f+.035f*patina,cover);
            } else if(id!=5u && id!=6u && id!=10u) {
                base*=.81;rough*=.77;coat=max(coat,.044f);
            }
        }
        if(weather==4.0 || (season==3.0 && !wet)) {
            float cover=saturate(n.z*1.65-.77+patina*.52);
            if(id==8u || id==16u) cover*=.37;
            base=blend(base,float3(.81,.865,.89),cover);
        }
    }
    if(d.player.x>0 && uint(d.player.x)==(tag&255u)) {
        emit+=float3(.13,.075,.018)*(.68+.77*pow(1.0-saturate(dot(n,eyeDirection())),3.0));
    }
    Finish value;
    value.base=base;value.rough=rough;value.metal=metal;value.ao=ao;value.coat=coat;
    value.emit=emit;value.n=n;
    return value;
}

float3 directLight(Finish m,float3 v,float3 l) {
    float3 h=normalize(v+l);
    float nl=saturate(dot(m.n,l)),nv=saturate(dot(m.n,v));
    float nh=saturate(dot(m.n,h)),vh=saturate(dot(v,h));
    float a=max(.034,m.rough*m.rough),a2=a*a;
    float b=(nh*nh*(a2-1)+1);
    float D=a2/(3.14159265*b*b+.00001);
    float k=(m.rough+1)*(m.rough+1)*.125;
    float V=.25/((nv*(1-k)+k)*(nl*(1-k)+k)+.0004);
    float3 f0=specularF0(m);
    float3 F=f0+(1-f0)*pow(1-vh,5.0);
    return nl*((1-F)*(1-m.metal)*m.base*.31831+D*F*V);
}
// Fixture locations are attached to the lamp, display and window models.
// The raster pass uses the same short-range falloff without shadow rays.
int keyFixture(float3 p,float3 n,CONST d) {
    int best=-1;float gain=0;
    for(int i=0;i<int(d.historyInfo.w);++i) {
        float4 source=d.sources[i];
        float3 to=source.xyz-p;
        float nDot=dot(n,to);
        float f=dot(to,to)/(source.w*source.w);
        // "to" points at the source. Reject receivers behind a desk
        // lamp or a screen before they can hide a nearer facing light.
        float facing=d.power[i].w<1.5?to.z:d.power[i].w>3.5?-to.x:-to.y;
        float priority=nDot>0 && facing>0?d.power[i].y*saturate(1-f)/(f+.064):0;
        if(priority>gain) {gain=priority;best=i;}
    }
    return best;
}
float3 fixtureRadiance(Finish m,float3 p,float3 v,int i,float3 delta,CONST d) {
    float4 source=d.sources[i],energy=d.power[i];
    float3 offset=source.xyz+delta-p;
    float d2=max(.001f,dot(offset,offset));
    float3 dir=offset*rsqrt(d2);
    float t=d2/(source.w*source.w);
    float window=saturate(1-t);
    float cone=energy.w<1.5?saturate(dir.z*1.42):saturate((energy.w>3.5?-dir.x:-dir.y)*1.38);
    float falloff=window*window*cone/(t+.082f);
    return min(float3(7,6,5),energy.xyz*directLight(m,v,dir)*falloff);
}
float3 atmosphere(float3 p,float3 c,CONST d) {
    float fog=saturate((.14+dot(-p,eyeDirection())/d.player.z)*.068);
    if(d.world.w==2.0) fog+=saturate(.16-dot(p,eyeDirection())/d.player.z*.13);
    if(d.player.y>=3.0) fog*=.12;
    return blend(max(float3(0,0,0),c),d.sky.xyz*.94,fog);
}
float3 litSurface(Finish m,float3 p,float shadow,float3 indirect,float3 reflection,CONST d) {
    float3 v=eyeDirection();
    float nl=saturate(dot(m.n,d.sun.xyz));
    float3 key=sunColour(d)*directLight(m,v,d.sun.xyz)*(3.92*d.sun.w*shadow);
    float room=d.player.y>=3.0?1.0:0.0;
    float3 fill=d.sky.xyz*(.42+.28*m.n.z+.10*m.n.x)+float3(.079,.058,.04);
    fill+=float3(.15,.092,.048)*(1-nl)*shadow*d.sky.w;
    fill*=1.0-.35*room*(1-d.sky.w);
    fill+=room*float3(.072,.056,.043)*(1.18-d.sky.w*.61)*(d.lighting.w<1.5?.28:1.0);
    if(d.quality.z<1.5) {
        if(room>.5) {
            for(int i=0;i<int(d.historyInfo.w);++i) {
                float3 to=d.sources[i].xyz-p;
                if(dot(to,to)<d.sources[i].w*d.sources[i].w && dot(m.n,to)>0.0f)
                    key+=fixtureRadiance(m,p,v,i,float3(0,0,0),d);
            }
        } else {
            int light=keyFixture(p,m.n,d);
            if(light>=0) key+=fixtureRadiance(m,p,v,light,float3(0,0,0),d);
        }
    }
    // Warm pools of light under the lamps and the plaza's shop fronts.
    if(d.lighting.w>1.5 && room==0.0 && d.player.y>.5) {
        float2 gap=abs(abs(p.xy)-float2(233,233));
        float2 along=abs(fract01(p.yx/62.0+.5)-.5)*62;
        float2 range=gap*gap+along*along;
        fill+=float3(1.9,1.02,.37)*exp(-min(range.x,range.y)*.0031)*(1-d.sky.w);
    }
    float3 bounce=m.base*(fill+indirect)*(d.lighting.y<1.5?1.0:m.ao)*(1-m.metal*.66)*(1-m.coat);
    float3 R=reflect(-v,m.n);
    float3 env=environment(R,d);
    float nv=saturate(dot(v,m.n));
    float3 F=specularF0(m);
    F+=(1.0-F)*pow(1.0-nv,5.0);
    if(d.quality.y>.5)
        key+=(reflection+env)*F*(1-m.rough*.94);
    return atmosphere(p,key+bounce+m.emit,d);
}
float historyWeight(float2 motion,float depthError,CONST d) {
    if(d.passInfo.x>.5 || depthError>.0018) return 0;
    float speed=length(motion);
    float trust=1-smoothstep(.00022f,.0018f,depthError);
    float w=d.quality.z>2.5?.90:.83;
    if(d.quality.z>2.5 && d.samples.z>1.5 && speed<.08 && d.lens.w<.5)
        w=1-1/min(d.samples.z,d.historyInfo.x+1);
    if(d.quality.z>2.5 && d.samples.z<1.5) w=0;
    // The previous projection handles uniform zoom just like a pan. Reduce
    // history on moving surfaces rather than discarding the whole frame.
    return trust*w*(1-(d.samples.w>.5?.29:.52)*smoothstep(.35f,10.0f,speed));
}
float3 background(float2 uv,CONST d) {
    return float3(.073,.091,.077)+d.sky.xyz*(.72-.53*uv.y);
}
float3 postColour(float2 uv,float3 colour,CONST d) {
    if((d.world.w==3.0 || d.world.w==4.0) && d.player.y>0 && d.player.y<3) {
        float snow=d.world.w==4.0?1.0:0.0;
        for(int i=0;i<2;++i) {
            float2 q=uv*d.size.zw/float(16+i*17);
            q.x+=.22*q.y;
            q.y-=d.world.x*blend(19.0,1.33,snow)*(1+i*.3);
            q.x+=sin(q.y*.29+d.world.x)*.26*snow;
            float chance=hash1(floor(q));
            float2 offset=fract01(q)-float2(.22+.64*chance,.5);
            offset.x*=blend(11.0,1.0,snow);
            float drop=1.0-smoothstep(.0,blend(.43,.103,snow),length(offset));
            colour+=float3(.64,.75,.82)*drop*step(.62,chance)*(.36+.71*snow);
        }
    }
    float2 edge=abs(uv-.5)*2;
    float vignette=1-.105*d.lens.x*dot(edge*edge,edge*edge);
    colour=max(float3(0,0,0),colour*vignette*1.11*d.grade.x);
    // Filmic shoulder with a little halation in the highlights.
    float3 mapped=colour*(2.51*colour+.03)/(colour*(2.43*colour+.59)+.14);
    if(d.grade.y>.5 && d.grade.y<1.5) {
        mapped=saturate((mapped-.35)*1.11+.35);
        mapped*=float3(1.018,.992,.932);
    }
    if(d.grade.y>=1.5) mapped=colour/(colour+.58);
    float3 gamma=sqrt(saturate(mapped));
    return saturate(gamma+float3(.009,.002,-.012)+((hash1(uv*d.size.zw)-.5)/255.0));
}
