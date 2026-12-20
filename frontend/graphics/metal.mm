// Apple Silicon. The interface and the miniature share one CAMetalLayer.
// All GPU references live on one serial queue. Only per-frame CPU uploads need
// a ring, static geometry and history textures are retained by the commands.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <MetalFX/MetalFX.h>
#include <SDL3/SDL_metal.h>
#include <cstring>
#include <stdexcept>
#include <sys/sysctl.h>
#include "scene.hpp"
#include "library.h"

namespace gui { namespace gfx {
namespace {
using Cmd=id<MTLCommandBuffer>;
using Tex=id<MTLTexture>;
using Buf=id<MTLBuffer>;
using Pipe=id<MTLRenderPipelineState>;
using Pass=id<MTLRenderCommandEncoder>;
constexpr auto display=MTLPixelFormatBGRA8Unorm;
constexpr auto hdrColour=MTLPixelFormatRGBA16Float;
constexpr auto velocity=MTLPixelFormatRG16Float;
constexpr auto zformat=MTLPixelFormatDepth32Float;
static_assert(sizeof(SDL_Vertex)==32 && sizeof(int)==4,"Metal UI layout");

void require(bool ok,const char* what,NSError* err=nil) {
    if(!ok) throw std::runtime_error(std::string("Metal · ")+what+
        (err?" · "+std::string(err.localizedDescription.UTF8String):""));
}
void finish(Cmd cmd) {
    if(!cmd) return;
    [cmd waitUntilCompleted];
    require(cmd.status==MTLCommandBufferStatusCompleted,"GPU",cmd.error);
}
struct Slot {
    Cmd last=nil;
    Buf vertices=nil,indices=nil,mask=nil,transforms=nil;
};
struct AppleView {
    SDL_MetalView view=nullptr;
    ~AppleView() { if(view) SDL_Metal_DestroyView(view); }
};
// Strong references are released on eviction. Normal command buffers retain
// the resources they reference until the last use on this serial queue.
struct MetalGeometry {
    std::uint64_t key=0;
    Buf world=nil,ids=nil,starts=nil,topScratch=nil;
    id<MTLAccelerationStructure> acceleration=nil;
    NSMutableArray<id<MTLAccelerationStructure>>* parts=nil;
    float actorTime=-1;
    std::uint64_t bytes() const {
        std::uint64_t total=world.allocatedSize+ids.allocatedSize+starts.allocatedSize+
                            topScratch.allocatedSize+acceleration.allocatedSize;
        for(id<MTLAccelerationStructure> part in parts) total+=part.allocatedSize;
        return total;
    }
};
struct MetalSurfaces {
    Technique shape;
    // Keep the macOS 13 protocol inside availability guards.
    id temporal=nil;
    Tex raw=nil,motion=nil,depth=nil,visibility=nil,history[2]={nil,nil};
    bool matches(const Technique& m) const {return depth && shape.sameMetalTargets(m);}
};
struct Metal final : Device {
    AppleView host;
    CAMetalLayer* layer=nil;
    Tex offscreen=nil;
    id<MTLDevice> gpu=nil;
    id<MTLCommandQueue> queue=nil;
    id<MTLDepthStencilState> depthTest=nil;
    MetalGeometry model;
    std::deque<MetalGeometry> recent;
    MetalSurfaces active,spare;
    Technique failedScale;
    void bindRays(Pass);
    Pipe hud=nil,shadow=nil,buildings=nil,trace=nil,visible=nil,primary=nil,camera=nil,resolve=nil,finalPass=nil;
    std::weak_ptr<Comparison> lastProof;
    Tex proof=nil,glyph=nil,shadows=nil;
    Slot frames[3];
    unsigned next=0;
    Scene scene;

    explicit Metal(SDL_Window*,Telemetry&);
    ~Metal() override {
        for(auto& f:frames) [f.last waitUntilCompleted];
    }
    SDL_Surface* render(Frame&,Telemetry&,bool) override;
    void present() override {} // presentDrawable is encoded before commit
    Pipe pipeline(id<MTLLibrary>,NSString*,NSString*,MTLPixelFormat,bool=false,bool=false,bool=false,int=-1);
    Tex texture(MTLPixelFormat,int,int,MTLTextureUsage extra=MTLTextureUsageUnknown);
    void targets(Telemetry&);
    void drawModel(Cmd,const Frame&,Telemetry&);
    void upload(Slot&,Cmd,Frame&);
    void compose(Slot&,Cmd,Tex,const Frame&,Telemetry&);
    void geometry(Cmd,Telemetry&);
    void triangles(Pass,Pipe,Telemetry&);
    void uploadBytes(Buf __strong& buf,const void* data,NSUInteger bytes) {
        if(!bytes) return;
        if(!buf || buf.length<bytes)
            buf=[gpu newBufferWithLength:(bytes+4095)&~NSUInteger(4095) options:MTLResourceStorageModeShared];
        require(buf!=nil,"shared buffer");
        std::memcpy(buf.contents,data,bytes);
    }
};

Pipe Metal::pipeline(id<MTLLibrary> lib,NSString* vs,NSString* ps,MTLPixelFormat fmt,
                     bool z,bool mv,bool alpha,int cameraMode) {
    MTLRenderPipelineDescriptor* p=[MTLRenderPipelineDescriptor new];
    p.label=ps?:vs;
    p.vertexFunction=[lib newFunctionWithName:vs];
    if(cameraMode>=0) {
        auto constants=[MTLFunctionConstantValues new];
        bool fromCamera=cameraMode!=0;
        [constants setConstantValue:&fromCamera type:MTLDataTypeBool atIndex:0];
        NSError* error=nil;
        p.fragmentFunction=[lib newFunctionWithName:ps constantValues:constants error:&error];
        require(p.fragmentFunction!=nil,p.label.UTF8String,error);
    } else if(ps) p.fragmentFunction=[lib newFunctionWithName:ps];
    require(p.vertexFunction && (!ps || p.fragmentFunction),p.label.UTF8String);
    auto a=p.colorAttachments[0];
    a.pixelFormat=fmt;
    if(mv) p.colorAttachments[1].pixelFormat=velocity;
    if(z) p.depthAttachmentPixelFormat=zformat;
    if(alpha) {
        a.blendingEnabled=YES;
        a.sourceRGBBlendFactor=MTLBlendFactorSourceAlpha;
        a.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
        a.sourceAlphaBlendFactor=MTLBlendFactorOne;
        a.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    }
    NSError* err=nil;
    Pipe result=[gpu newRenderPipelineStateWithDescriptor:p error:&err];
    require(result!=nil,p.label.UTF8String,err);
    return result;
}

Tex Metal::texture(MTLPixelFormat fmt,int w,int h,MTLTextureUsage extra) {
    auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
    d.storageMode=MTLStorageModePrivate;
    d.usage=MTLTextureUsage(MTLTextureUsageShaderRead|extra|
        (fmt==MTLPixelFormatR8Unorm?0:MTLTextureUsageRenderTarget));
    Tex t=[gpu newTextureWithDescriptor:d];
    require(t!=nil,"texture");
    return t;
}

Metal::Metal(SDL_Window* window,Telemetry& meter) {
    @autoreleasepool {
        gpu=MTLCreateSystemDefaultDevice();
        require(gpu!=nil,"MTLCreateSystemDefaultDevice");
        if(!SDL_GetBooleanProperty(SDL_GetWindowProperties(window),BackgroundProbe,false)) {
            host.view=SDL_Metal_CreateView(window);
            require(host.view!=nullptr,SDL_GetError());
            layer=(__bridge CAMetalLayer*)SDL_Metal_GetLayer(host.view);
            require(layer!=nil,"CAMetalLayer");
            layer.device=gpu;layer.pixelFormat=display;
            layer.framebufferOnly=NO;
        }
        queue=[gpu newCommandQueue];
        require(queue!=nil,"command queue");
        auto& c=meter.caps;
        c.api="Metal";c.gpu=gpu.name.UTF8String;
        c.memoryMiB=float(gpu.recommendedMaxWorkingSetSize)/1048576.f;
        c.uma=gpu.hasUnifiedMemory;
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 140000
        if(@available(macOS 14.0,*)) c.fastRay=[gpu supportsFamily:MTLGPUFamilyApple9];
#endif
        c.driver=NSProcessInfo.processInfo.operatingSystemVersionString.UTF8String;
        char brand[256]={};size_t size=sizeof(brand)-1;
        c.cpu=sysctlbyname("machdep.cpu.brand_string",brand,&size,nullptr,0)==0?brand:"Apple Silicon";
        if(@available(macOS 13.0,*)) c.filters[5]=[MTLFXTemporalScalerDescriptor supportsDevice:gpu];
        NSError* err=nil;
        auto opts=[MTLCompileOptions new];
        auto src=[NSString stringWithUTF8String:metalSource];
        id<MTLLibrary> lib=nil;
        if(@available(macOS 12.0,*)) {
            if(!SDL_GetHintBoolean("MIMI_DISABLE_RAYS",false) &&
               gpu.supportsRaytracing && gpu.supportsRaytracingFromRender) {
                opts.preprocessorMacros=@{@"MIMI_METAL_RAYS":@1};
                lib=[gpu newLibraryWithSource:src options:opts error:&err];
                if(lib) try {
                    visible=pipeline(lib,@"buildingVS",@"visibilityPS",MTLPixelFormatRG32Uint,true);
                    trace=pipeline(lib,@"planeVS",@"tracePS",hdrColour,false,true,false,0);
                    c.ray=true;
                    primary=pipeline(lib,@"planeVS",@"primaryPS",MTLPixelFormatRG32Uint,true);
                    camera=pipeline(lib,@"planeVS",@"tracePS",hdrColour,false,true,false,1);
                    c.fullPath=true;
                } catch(const std::exception& e) { c.reason=e.what(); }
                if(!lib && err) c.reason=err.localizedDescription.UTF8String;
            }
        }
        if(!lib) {
            opts.preprocessorMacros=@{};
            lib=[gpu newLibraryWithSource:src options:opts error:&err];
        }
        require(lib!=nil,"shader library",err);
        hud=pipeline(lib,@"hudVS",@"hudPS",display,false,false,true);
        shadow=pipeline(lib,@"shadowVS",nil,MTLPixelFormatInvalid,true);
        buildings=pipeline(lib,@"buildingVS",@"buildingPS",hdrColour,true,true);
        resolve=pipeline(lib,@"planeVS",@"resolvePS",hdrColour);
        finalPass=pipeline(lib,@"planeVS",@"finishPS",display);
        auto d=[MTLDepthStencilDescriptor new];
        d.depthWriteEnabled=YES;d.depthCompareFunction=MTLCompareFunctionLessEqual;
        depthTest=[gpu newDepthStencilStateWithDescriptor:d];
        require(depthTest!=nil,"depth compare");
        glyph=texture(MTLPixelFormatR8Unorm,Board::width,Board::height);
    }
}

void Metal::targets(Telemetry& t) {
    auto& m=scene.mode;
    if(!geometryAllowance(t.caps)) {recent.clear();spare={};}
    if(!shadows || int(shadows.width)!=m.shadow)
        shadows=texture(zformat,m.shadow,m.shadow);
    // A scaler can reject an individual size. Keep other sizes and the
    // player's requested filter intact and retry after a resolution change.
    auto fallback=[&] {
        scene.resolved.filter=m.filter=1;
        scene.resolved.upscale=m.upscale=5;
        m.width=m.outW;m.height=m.outH;
        t.notes+="MetalFX 无法建立本次输出尺寸，已回退到原生时域抗锯齿。";
    };
    if(m.filter==5 && m.sameSize(failedScale)) fallback();
    else failedScale={};
    if(active.matches(m)) return;
    const bool retain=canKeepSurfaces(t.caps,active.shape,m);
    if(retain && spare.matches(m)) {std::swap(active,spare);return;}
    if(retain) spare=std::move(active);
    else spare={};
    active={};
    MTLTextureUsage in=MTLTextureUsageUnknown,z=in,mv=in,out=in;
    if(@available(macOS 13.0,*)) {
        if(m.filter==5) {
            auto d=[MTLFXTemporalScalerDescriptor new];
            d.inputWidth=m.width;d.inputHeight=m.height;
            d.outputWidth=m.outW;d.outputHeight=m.outH;
            d.colorTextureFormat=hdrColour;d.depthTextureFormat=zformat;
            d.motionTextureFormat=velocity;d.outputTextureFormat=hdrColour;
            d.autoExposureEnabled=YES;
            id<MTLFXTemporalScaler> scaler=[d newTemporalScalerWithDevice:gpu];
            active.temporal=scaler;
            if(scaler) {
                in=scaler.colorTextureUsage;z=scaler.depthTextureUsage;
                mv=scaler.motionTextureUsage;out=scaler.outputTextureUsage;
            } else {
                failedScale=m;
                fallback();
                if(spare.matches(m)) {std::swap(active,spare);return;}
            }
        }
    }
    active.shape=m;
    active.raw=texture(hdrColour,m.width,m.height,in);
    active.motion=texture(velocity,m.width,m.height,mv);
    active.depth=texture(zformat,m.width,m.height,z);
    // resolvePS reads triangle identifiers only in full-path mode. Supply
    // a valid one-texel binding for the raster-only Metal library as well.
    active.visibility=texture(MTLPixelFormatRG32Uint,m.light>1?m.width:1,m.light>1?m.height:1);
    active.history[0]=texture(hdrColour,m.outW,m.outH,out);
    // The MetalFX context owns its temporal data. A single output suffices
    // because composition and the next resolve execute on the same queue.
    active.history[1]=active.temporal?active.history[0]:texture(hdrColour,m.outW,m.outH,out);
}
void Metal::geometry(Cmd cmd,Telemetry& t) {
    const auto& mesh=scene.mesh;
    if(model.key!=mesh.key) {
        const auto hit=std::find_if(recent.begin(),recent.end(),[&](const MetalGeometry& g){return g.key==mesh.key;});
        MetalGeometry nextModel;
        if(hit!=recent.end()) {nextModel=std::move(*hit);recent.erase(hit);}
        if(model.key) recent.push_front(std::move(model));
        model=std::move(nextModel);
        const auto budget=geometryAllowance(t.caps);
        std::uint64_t total=0;
        for(const auto& entry:recent) total+=entry.bytes();
        while(total>budget || recent.size()>7) {total-=recent.back().bytes();recent.pop_back();}
    }
    if(!model.world) {
        model.key=mesh.key;
        uploadBytes(model.world,mesh.vertices.data(),mesh.vertices.size()*sizeof(Vertex));
        uploadBytes(model.ids,mesh.indices.data(),mesh.indices.size()*sizeof(uint));
    }
    auto& acceleration=model.acceleration;
    auto& actorTime=model.actorTime;
    auto& parts=model.parts;
    auto& topScratch=model.topScratch;
    if(scene.mode.light<=1 || (acceleration && (mesh.moving.empty() || actorTime==scene.u.world.x))) return;
    if(@available(macOS 12.0,*)) {
        const NSUInteger count=1+mesh.moving.size();
        if(!parts) {
            parts=[NSMutableArray arrayWithCapacity:count];
            std::vector<uint> offsets(count);
            auto encoder=[cmd accelerationStructureCommandEncoder];
            encoder.label=@"District · rigid meshes";
            for(NSUInteger i=0;i<count;++i) {
                const auto first=i?mesh.moving[i-1].first:0;
                offsets[i]=first/3;
                auto triangle=[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
                triangle.vertexBuffer=model.world;triangle.vertexStride=sizeof(Vertex);
                triangle.indexBuffer=model.ids;triangle.indexType=MTLIndexTypeUInt32;
                triangle.indexBufferOffset=first*sizeof(uint);
                triangle.triangleCount=(i?mesh.moving[i-1].count:mesh.staticIndices)/3;
                triangle.opaque=YES;
                auto d=[MTLPrimitiveAccelerationStructureDescriptor descriptor];
                d.geometryDescriptors=@[triangle];
                auto sizes=[gpu accelerationStructureSizesWithDescriptor:d];
                auto part=[gpu newAccelerationStructureWithSize:sizes.accelerationStructureSize];
                Buf scratch=[gpu newBufferWithLength:std::max<NSUInteger>(sizes.buildScratchBufferSize,256)
                                             options:MTLResourceStorageModePrivate];
                if(!part || !scratch) break;
                [encoder buildAccelerationStructure:part descriptor:d scratchBuffer:scratch scratchBufferOffset:0];
                [parts addObject:part];
            }
            [encoder endEncoding];
            uploadBytes(model.starts,offsets.data(),offsets.size()*sizeof(uint));
        }
        if(parts.count==count) {
            std::vector<MTLAccelerationStructureInstanceDescriptor> transforms(count);
            for(NSUInteger i=0;i<count;++i) {
                auto& inst=transforms[i];
                V3 p=i?motionOffset(mesh.moving[i-1].tag,scene.u.world.x):V3{};
                const float columns[]={1,0,0,0,1,0,0,0,1,p.x,p.y,p.z};
                static_assert(sizeof(inst.transformationMatrix)==sizeof(columns),"Packed 3x4 transform");
                std::memcpy(&inst.transformationMatrix,columns,sizeof(columns));
                inst.mask=255;inst.accelerationStructureIndex=uint(i);
            }
            Slot& slot=frames[(next-1)%3];
            uploadBytes(slot.transforms,transforms.data(),transforms.size()*sizeof(transforms[0]));
            auto d=[MTLInstanceAccelerationStructureDescriptor descriptor];
            d.instanceDescriptorBuffer=slot.transforms;
            d.instancedAccelerationStructures=parts;
            d.instanceCount=count;
            d.usage=MTLAccelerationStructureUsageRefit;
            const bool refit=acceleration!=nil;
            if(!refit) {
                auto sizes=[gpu accelerationStructureSizesWithDescriptor:d];
                acceleration=[gpu newAccelerationStructureWithSize:sizes.accelerationStructureSize];
                NSUInteger length=std::max(sizes.buildScratchBufferSize,sizes.refitScratchBufferSize);
                topScratch=[gpu newBufferWithLength:std::max<NSUInteger>(length,256) options:MTLResourceStorageModePrivate];
            }
            if(acceleration && topScratch) {
                auto as=[cmd accelerationStructureCommandEncoder];
                as.label=@"District · actor transforms";
                if(refit) [as refitAccelerationStructure:acceleration descriptor:d destination:acceleration
                                      scratchBuffer:topScratch scratchBufferOffset:0];
                else [as buildAccelerationStructure:acceleration descriptor:d scratchBuffer:topScratch scratchBufferOffset:0];
                [as endEncoding];actorTime=scene.u.world.x;
                return;
            }
        }
    }
    acceleration=nil;parts=nil;topScratch=nil;model.starts=nil;
    recent.clear();spare={};
    t.caps.ray=t.caps.fullPath=false;
    scene.mode.light=t.lightingMode=1;scene.u.quality.z=1;
    scene.resolved.fullPath=0;scene.u.samples.w=0;
    t.notes="无法分配光线追踪结构，本次运行使用常规光照。";
}
void Metal::bindRays(Pass e) {
    if(@available(macOS 12.0,*)) {
        // Indirectly referenced geometry must be kept resident for tracing.
        for(id<MTLAccelerationStructure> part in model.parts)
            [e useResource:part usage:MTLResourceUsageRead stages:MTLRenderStageFragment];
        [e setFragmentAccelerationStructure:model.acceleration atBufferIndex:2];
        [e setFragmentBuffer:model.world offset:0 atIndex:3];
        [e setFragmentBuffer:model.ids offset:0 atIndex:4];
        [e setFragmentBuffer:model.starts offset:0 atIndex:5];
    }
}
void Metal::triangles(Pass e,Pipe pipe,Telemetry& t) {
    [e setRenderPipelineState:pipe];
    [e setDepthStencilState:depthTest];
    [e setVertexBuffer:model.world offset:0 atIndex:0];
    [e setVertexBytes:&scene.u length:sizeof(Uniforms) atIndex:1];
    [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:scene.mesh.indices.size()
                   indexType:MTLIndexTypeUInt32 indexBuffer:model.ids indexBufferOffset:0];
    [e endEncoding];++t.draws;
}
void setDepth(MTLRenderPassDescriptor* pass,Tex d) {
    auto a=pass.depthAttachment;
    a.texture=d;a.loadAction=MTLLoadActionClear;a.clearDepth=1;
    a.storeAction=MTLStoreActionStore;
}
void setTarget(MTLRenderPassDescriptor* pass,int index,Tex target,MTLClearColor clear) {
    auto a=pass.colorAttachments[index];
    a.texture=target;a.loadAction=MTLLoadActionClear;a.clearColor=clear;a.storeAction=MTLStoreActionStore;
}
void Metal::drawModel(Cmd cmd,const Frame& f,Telemetry& t) {
    const auto& depth=active.depth;
    const auto& visibility=active.visibility;
    const auto& motion=active.motion;
    const auto& raw=active.raw;
    const auto& history=active.history;
    geometry(cmd,t);
    scene.report(f,t);
    const auto& u=scene.u;
    const bool rays=scene.mode.light>1;
    if(scene.updateShadow()) {
        auto shadowPass=[MTLRenderPassDescriptor renderPassDescriptor];
        setDepth(shadowPass,shadows);
        Pass e=[cmd renderCommandEncoderWithDescriptor:shadowPass];
        e.label=@"Sun · shadow map";
        triangles(e,shadow,t);
    }
    if(rays) {
        auto vis=[MTLRenderPassDescriptor renderPassDescriptor];
        setDepth(vis,depth);setTarget(vis,0,visibility,MTLClearColorMake(0,0,0,0));
        Pass e=[cmd renderCommandEncoderWithDescriptor:vis];
        e.label=@"Miniature · primary visibility";
        if(scene.resolved.fullPath) {
            [e setDepthStencilState:depthTest];
            [e setFragmentBytes:&u length:sizeof(u) atIndex:1];
            [e setRenderPipelineState:primary];bindRays(e);
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [e endEncoding];++t.draws;
        } else triangles(e,visible,t);
    }
    auto d=[MTLRenderPassDescriptor renderPassDescriptor];
    if(!rays) setDepth(d,depth);
    setTarget(d,0,raw,MTLClearColorMake(.073+.47*u.sky.x,.091+.47*u.sky.y,.077+.47*u.sky.z,1));
    setTarget(d,1,motion,MTLClearColorMake(0,0,0,0));
    Pass e=[cmd renderCommandEncoderWithDescriptor:d];
    e.label=@"Miniature · colour and motion";
    [e setFragmentTexture:shadows atIndex:1];
    [e setFragmentBytes:&u length:sizeof(Uniforms) atIndex:1];
    if(rays) {
        [e setRenderPipelineState:(scene.resolved.fullPath?camera:trace)];bindRays(e);
        [e setFragmentTexture:depth atIndex:3];[e setFragmentTexture:visibility atIndex:11];
        [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [e endEncoding];++t.draws;
    } else triangles(e,buildings,t);
    Tex current=history[scene.counter&1];
    if(@available(macOS 13.0,*)) {
        id<MTLFXTemporalScaler> scaler=active.temporal;
        if(scaler) {
            scaler.colorTexture=raw;scaler.motionTexture=motion;scaler.depthTexture=depth;
            scaler.outputTexture=current;
            scaler.motionVectorScaleX=1;scaler.motionVectorScaleY=1;
            scaler.jitterOffsetX=u.temporal.x;scaler.jitterOffsetY=u.temporal.y;
            scaler.reset=scene.reset;scaler.depthReversed=NO;
            [scaler encodeToCommandBuffer:cmd];++t.draws;
            return;
        }
    }
    d=[MTLRenderPassDescriptor renderPassDescriptor];
    setTarget(d,0,current,MTLClearColorMake(0,0,0,0));
    e=[cmd renderCommandEncoderWithDescriptor:d];
    e.label=@"Temporal resolve";
    [e setRenderPipelineState:resolve];
    [e setFragmentBytes:&u length:sizeof(Uniforms) atIndex:1];
    [e setFragmentTexture:raw atIndex:2];[e setFragmentTexture:depth atIndex:3];
    [e setFragmentTexture:visibility atIndex:11];
    [e setFragmentTexture:motion atIndex:4];[e setFragmentTexture:history[1-(scene.counter&1)] atIndex:5];
    [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [e endEncoding];++t.draws;
}

void Metal::upload(Slot& slot,Cmd cmd,Frame& f) {
    uploadBytes(slot.vertices,f.vertices.data(),f.vertices.size()*sizeof(SDL_Vertex));
    uploadBytes(slot.indices,f.indices.data(),f.indices.size()*sizeof(int));
    if(!f.comparison) {proof=nil;lastProof.reset();}
    else if(f.comparison!=lastProof.lock()) {
        const auto& pair=*f.comparison;
        proof=texture(MTLPixelFormatRGBA8Unorm,pair.w,pair.h*2);
        Buf source=nil;uploadBytes(source,pair.rgba.data(),pair.rgba.size());
        auto copy=[cmd blitCommandEncoder];
        [copy copyFromBuffer:source sourceOffset:0 sourceBytesPerRow:pair.stride
          sourceBytesPerImage:pair.stride*pair.h*2 sourceSize:MTLSizeMake(pair.w,pair.h*2,1)
                    toTexture:proof destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];
        [copy endEncoding];lastProof=f.comparison;
    }
    auto& a=f.atlas;
    if(a.dirtyEnd<=a.dirtyBegin) return;
    const int rows=a.dirtyEnd-a.dirtyBegin;
    uploadBytes(slot.mask,&a.pixels[a.width*a.dirtyBegin],rows*a.width);
    auto blit=[cmd blitCommandEncoder];
    blit.label=@"Journal · updated glyphs";
    [blit copyFromBuffer:slot.mask sourceOffset:0 sourceBytesPerRow:a.width
     sourceBytesPerImage:rows*a.width sourceSize:MTLSizeMake(a.width,rows,1)
               toTexture:glyph destinationSlice:0 destinationLevel:0
       destinationOrigin:MTLOriginMake(0,a.dirtyBegin,0)];
    [blit endEncoding];
    a.dirtyBegin=a.height;a.dirtyEnd=0;
}
void Metal::compose(Slot& slot,Cmd cmd,Tex dst,const Frame& f,Telemetry& t) {
    auto d=[MTLRenderPassDescriptor renderPassDescriptor];
    setTarget(d,0,dst,MTLClearColorMake(f.clear.r/255.,f.clear.g/255.,f.clear.b/255.,1));
    Pass e=[cmd renderCommandEncoderWithDescriptor:d];
    e.label=@"Output · viewport and full resolution type";
    auto& u=scene.u;
    [e setVertexBytes:&u length:sizeof(u) atIndex:1];
    [e setFragmentBytes:&u length:sizeof(u) atIndex:1];
    [e setFragmentTexture:glyph atIndex:0];
    [e setFragmentTexture:(proof?proof:glyph) atIndex:10];
    const MTLViewport full={0,0,double(f.outW),double(f.outH),0,1};
    for(const auto& draw:f.batches) {
        if(draw.view && !scene.active) continue;
        SDL_Rect r=draw.view?scene.viewport:f.physical(draw.clip);
        if(r.w<=0 || r.h<=0) continue;
        MTLScissorRect sc={NSUInteger(r.x),NSUInteger(r.y),NSUInteger(r.w),NSUInteger(r.h)};
        [e setScissorRect:sc];
        if(draw.view) {
            const MTLViewport vp={double(r.x),double(r.y),double(r.w),double(r.h),0,1};
            [e setViewport:vp];
            [e setRenderPipelineState:finalPass];
            [e setFragmentTexture:active.history[scene.counter&1] atIndex:6];
            [e setFragmentTexture:active.motion atIndex:4];
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [e setViewport:full];
        } else {
            [e setRenderPipelineState:hud];
            [e setVertexBuffer:slot.vertices offset:0 atIndex:0];
            [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:draw.count
                indexType:MTLIndexTypeUInt32 indexBuffer:slot.indices indexBufferOffset:draw.start*sizeof(int)];
        }
        ++t.draws;
    }
    [e endEncoding];
}
SDL_Surface* Metal::render(Frame& f,Telemetry& t,bool capture) {
    @autoreleasepool {
        Slot& s=frames[next++%3];
        if(s.last) {
            finish(s.last);
            t.gpuTime=float((s.last.GPUEndTime-s.last.GPUStartTime)*1000);
            s.last=nil;
        }
        id<CAMetalDrawable> drawable=nil;
        if(layer) {
            if(layer.drawableSize.width!=f.outW || layer.drawableSize.height!=f.outH)
                layer.drawableSize=CGSizeMake(f.outW,f.outH);
            if(layer.displaySyncEnabled!=BOOL(f.options.vsync)) layer.displaySyncEnabled=f.options.vsync;
            drawable=[layer nextDrawable];
            if(!drawable || int(drawable.texture.width)!=f.outW || int(drawable.texture.height)!=f.outH) {
                // A live resize can briefly drop a drawable. Retain the meshes.
                scene.invalidate();
                t.presented=0;
                return nullptr;
            }
        } else if(!offscreen || int(offscreen.width)!=f.outW || int(offscreen.height)!=f.outH) {
            // Share the normal render and readback path without a Cocoa view.
            offscreen=texture(display,f.outW,f.outH,MTLTextureUsageRenderTarget);
        }
        Tex destination=drawable?drawable.texture:offscreen;
        scene.plan(f,t);
        // Finalize input dimensions before computing jitter or deciding
        // whether a viewport change invalidates the previous history.
        if(scene.active) targets(t);
        scene.prepare(f,t);
        Cmd cmd=[queue commandBuffer];
        require(cmd!=nil,"command buffer");
        cmd.label=@"MimiEnterprise";
        upload(s,cmd,f);
        if(scene.active) drawModel(cmd,f,t);
        compose(s,cmd,destination,f,t);
        const NSUInteger stride=(NSUInteger(f.outW)*4+255)&~NSUInteger(255);
        Buf copy=nil;
        if(capture) {
            copy=[gpu newBufferWithLength:stride*f.outH options:MTLResourceStorageModeShared];
            require(copy!=nil,"readback");
            auto blit=[cmd blitCommandEncoder];
            [blit copyFromTexture:destination sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
               sourceSize:MTLSizeMake(f.outW,f.outH,1) toBuffer:copy destinationOffset:0
               destinationBytesPerRow:stride destinationBytesPerImage:stride*f.outH];
            [blit endEncoding];
        }
        if(drawable) [cmd presentDrawable:drawable];
        [cmd commit];s.last=cmd;
        t.presented=drawable?1:0;
        t.caps.usedMiB=float(gpu.currentAllocatedSize)/1048576.f;
        if(!capture) return nullptr;
        finish(cmd);
        auto* image=SDL_CreateSurface(f.outW,f.outH,SDL_PIXELFORMAT_BGRA32);
        if(image) for(int y=0;y<f.outH;++y)
            std::memcpy(static_cast<unsigned char*>(image->pixels)+y*image->pitch,
                        static_cast<const unsigned char*>(copy.contents)+y*stride,f.outW*4);
        return image;
    }
}
} // namespace
std::unique_ptr<Device> createDevice(SDL_Window* w,Telemetry& t) {
    return std::make_unique<Metal>(w,t);
}
}} // namespace gui::gfx
