/* GXM Depth Range Probe v1. Observational test, no assumed hardware expectations.
 * New test code: SPDX-License-Identifier: MIT
 * Bundled shader and debug screen licenses are retained in vendor/.
 */
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/ctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include "programs.h"
#include "debugScreen.h"
#define SIDE 64
#define REGION 65536
#define MIB 1048576
#define RW (SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE)
#define DIR "ux0:data/gxm-depth-range-probe"
static int logfd = -1, case_id, api_errors;
static SceGxmContext *ctx;
static SceGxmRenderTarget *target;
static SceGxmShaderPatcher *patcher;
static SceGxmVertexProgram *vp;
static SceGxmFragmentProgram *fp;
static SceGxmShaderPatcherId ids[2];
static const SceGxmProgramParameter *wvp, *color_param;
static SceGxmColorSurface color_surface;
static SceGxmDepthStencilSurface depth_surface;
static unsigned char *color_mem;
static uint32_t *depth_words;
static int reference_clear;
static uint32_t float_bits(float x) { uint32_t u; memcpy(&u,&x,sizeof(u)); return u; }
static float from_bits(uint32_t u) { float x; memcpy(&x,&u,sizeof(x)); return x; }
static char host_mem[SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE] __attribute__((aligned(16)));
static char patch_host[REGION] __attribute__((aligned(16)));
static unsigned patch_used;
static void *geometry;
static const uint16_t *indices;
struct block { SceUID uid; void *base; int mapping; };
static struct block blocks[12];
static int block_count;
static void logline(const char *fmt, ...) {
    char text[1024]; va_list ap; va_start(ap,fmt);
    int n = vsnprintf(text,sizeof(text),fmt,ap); va_end(ap);
    if (n < 0) return;
    if (n >= (int)sizeof(text)) n=sizeof(text)-1;
    if (logfd >= 0) {
        int done=0;
        while(done<n) { int r=sceIoWrite(logfd,text+done,n-done); if(r<=0) break; done+=r; }
    }
}
static void check(int result,const char *label) {
    if(result < 0) { logline("ERROR %s = 0x%08x\n",label,(unsigned)result);
        psvDebugScreenPrintf("ERROR: %s (%08x)\nSee log.\n",label,(unsigned)result);
        if(logfd>=0) sceIoClose(logfd);
        sceKernelDelayThread(5000000); sceKernelExitProcess(1); }
}
#define CHECK(x) check((x),#x)
static void *allocate(unsigned size,int mapping,unsigned *offset) {
    struct block *b=&blocks[block_count++];
    if(block_count > 12) { check(-1,"allocation table overflow"); return NULL; }
    b->uid=sceKernelAllocMemBlock("depth probe",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,size,NULL);
    check(b->uid,"allocate uncached memory"); CHECK(sceKernelGetMemBlockBase(b->uid,&b->base));
    b->mapping=mapping;
    if(mapping==1) CHECK(sceGxmMapMemory(b->base,size,RW));
    if(mapping==2) CHECK(sceGxmMapVertexUsseMemory(b->base,size,offset));
    if(mapping==3) CHECK(sceGxmMapFragmentUsseMemory(b->base,size,offset));
    memset(b->base,0,size);return b->base;
}
static void *patch_alloc(void *ud,SceSize size) {
    (void)ud; unsigned start=patch_used; patch_used+=(size+15)&~15u;
    return patch_used <= sizeof(patch_host) ? patch_host+start : NULL;
}
static void patch_free(void *ud,void *mem) { (void)ud; (void)mem; }
static void display_callback(const void *data) { (void)data; }
static void initialize(void) {
    SceGxmInitializeParams init={0};init.displayQueueMaxPendingCount=2;
    init.displayQueueCallback=display_callback;init.displayQueueCallbackDataSize=4;
    init.parameterBufferSize=SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
    CHECK(sceGxmInitialize(&init));
    char *rings=allocate(4*MIB,1,NULL); unsigned ru=0,vu=0,fu=0;
    void *ring_usse=allocate(REGION,3,&ru);
    SceGxmContextParams c={0}; c.hostMem=host_mem;c.hostMemSize=sizeof(host_mem);
    c.vdmRingBufferMem=rings;c.vdmRingBufferMemSize=SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE;
    c.vertexRingBufferMem=rings+MIB;c.vertexRingBufferMemSize=SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE;
    c.fragmentRingBufferMem=rings+256*1024;c.fragmentRingBufferMemSize=SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE;
    c.fragmentUsseRingBufferMem=ring_usse;c.fragmentUsseRingBufferMemSize=REGION;c.fragmentUsseRingBufferOffset=ru;
    CHECK(sceGxmCreateContext(&c,&ctx));
    SceGxmRenderTargetParams t={0};t.width=SIDE;t.height=SIDE;t.scenesPerFrame=1;
    t.multisampleMode=SCE_GXM_MULTISAMPLE_NONE;t.driverMemBlock=-1;
    CHECK(sceGxmCreateRenderTarget(&t,&target));
    SceGxmShaderPatcherParams p={0};p.hostAllocCallback=patch_alloc;p.hostFreeCallback=patch_free;
    p.bufferMem=allocate(REGION,1,NULL);p.bufferMemSize=REGION;
    p.vertexUsseMem=allocate(REGION,2,&vu);p.vertexUsseMemSize=REGION;p.vertexUsseOffset=vu;
    p.fragmentUsseMem=allocate(REGION,3,&fu);p.fragmentUsseMemSize=REGION;p.fragmentUsseOffset=fu;
    CHECK(sceGxmShaderPatcherCreate(&p,&patcher));
    CHECK(sceGxmShaderPatcherRegisterProgram(patcher,(const SceGxmProgram *)texture_v_gxp,&ids[0]));
    CHECK(sceGxmShaderPatcherRegisterProgram(patcher,(const SceGxmProgram *)clear_f_gxp,&ids[1]));
    const SceGxmProgram *v= sceGxmShaderPatcherGetProgramFromId(ids[0]);
    const SceGxmProgramParameter *pos=sceGxmProgramFindParameterByName(v,"aPosition");
    const SceGxmProgramParameter *tex=sceGxmProgramFindParameterByName(v,"aTexcoord");
    wvp=sceGxmProgramFindParameterByName(v,"wvp");
    color_param=sceGxmProgramFindParameterByName(sceGxmShaderPatcherGetProgramFromId(ids[1]),"uClearColor");
    if(!pos||!tex||!wvp||!color_param) check(-1,"shader parameters");
    SceGxmVertexAttribute a[2]={{0}};
    a[0].streamIndex=0;a[0].offset=0;a[0].format=SCE_GXM_ATTRIBUTE_FORMAT_F32;a[0].componentCount=3;
    a[0].regIndex=sceGxmProgramParameterGetResourceIndex(pos);
    a[1].streamIndex=0;a[1].offset=12;a[1].format=SCE_GXM_ATTRIBUTE_FORMAT_F32;a[1].componentCount=2;
    a[1].regIndex=sceGxmProgramParameterGetResourceIndex(tex);
    SceGxmVertexStream stream={.stride=20,.indexSource=SCE_GXM_INDEX_SOURCE_INDEX_16BIT};
    CHECK(sceGxmShaderPatcherCreateVertexProgram(patcher,ids[0],a,2,&stream,1,&vp));
    CHECK(sceGxmShaderPatcherCreateFragmentProgram(patcher,ids[1],SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,SCE_GXM_MULTISAMPLE_NONE,NULL,v,&fp));
    color_mem=allocate(REGION,1,NULL); void *depth_mem=allocate(REGION,1,NULL); depth_words=depth_mem;
    CHECK(sceGxmColorSurfaceInit(&color_surface,SCE_GXM_COLOR_FORMAT_A8B8G8R8,SCE_GXM_COLOR_SURFACE_LINEAR,
          SCE_GXM_COLOR_SURFACE_SCALE_NONE,SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,SIDE,SIDE,SIDE,color_mem));
    CHECK(sceGxmDepthStencilSurfaceInit(&depth_surface,SCE_GXM_DEPTH_STENCIL_FORMAT_DF32,
          SCE_GXM_DEPTH_STENCIL_SURFACE_TILED,SIDE,depth_mem,NULL));
    sceGxmDepthStencilSurfaceSetBackgroundDepth(&depth_surface,1.0f);
    sceGxmDepthStencilSurfaceSetForceStoreMode(&depth_surface,SCE_GXM_DEPTH_STENCIL_FORCE_STORE_ENABLED);
    geometry=rings+3*MIB;
    const float verts[15]={0,0,0,0,0, 1,0,0,0,0, 0,1,0,0,0};
    memcpy(geometry,verts,sizeof(verts));uint16_t *idx=(uint16_t *)(rings+3*MIB+4096);
    idx[0]=0;idx[1]=1;idx[2]=2;indices=idx;
    logline("INIT_OK shader=libvita2d_texture_v_plus_clear_f matrix=column_major\n");
}
/* Base vertices (0,0,0),(1,0,0),(0,1,0). Matrix maps them to the
 * exact four-component output positions p[0..2]. This exercises arbitrary W
 * without modifying precompiled USSE shader bytes. */
static void draw(const float p[3][4],const float color[4]) {
    float m[16]={0};
    for(int k=0;k<4;k++) {m[k]=p[1][k]-p[0][k];m[4+k]=p[2][k]-p[0][k];m[12+k]=p[0][k];}
    void *u=NULL;CHECK(sceGxmReserveVertexDefaultUniformBuffer(ctx,&u));
    CHECK(sceGxmSetUniformDataF(u,wvp,0,16,m));
    CHECK(sceGxmReserveFragmentDefaultUniformBuffer(ctx,&u));
    CHECK(sceGxmSetUniformDataF(u,color_param,0,4,color));
    CHECK(sceGxmSetVertexStream(ctx,0,geometry));
    CHECK(sceGxmDraw(ctx,SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_INDEX_FORMAT_U16,indices,3));
}
static const float blue[4]={0,0,1,1},red[4]={1,0,0,1};
static const int sample[8]={4,12,20,28,36,44,52,60};
static void record(const char *name,int viewport,const float p[3][4],SceGxmDepthFunc func,const char *func_name,float reference) {
    int id=case_id++;
    logline("BEGIN %03d %s viewport=%s func=%s ref=%.9g\n",id,name,viewport?"on":"off",func_name,(double)reference);
    for(int k=0;k<3;k++) logline("POS%d %.9g %.9g %.9g %.9g\n",k,(double)p[k][0],(double)p[k][1],(double)p[k][2],(double)p[k][3]);
    sceIoSyncByFd(logfd,0);
    logline("INPUT_BITS probe=%08x reference=%08x reference_source=%s\n",float_bits(p[0][2]),float_bits(reference),reference_clear?"background_clear":"vertex_draw");
    sceGxmDepthStencilSurfaceSetBackgroundDepth(&depth_surface,reference_clear?reference:0.0f);
    CHECK(sceGxmBeginScene(ctx,0,target,NULL,NULL,NULL,&color_surface,&depth_surface));
    sceGxmSetVertexProgram(ctx,vp);sceGxmSetFragmentProgram(ctx,fp);
    sceGxmSetCullMode(ctx,SCE_GXM_CULL_NONE);sceGxmSetWBufferEnable(ctx,SCE_GXM_WBUFFER_DISABLED);
    sceGxmSetWClampEnable(ctx,SCE_GXM_WCLAMP_MODE_DISABLED);
    sceGxmSetViewport(ctx,32,32,32,32,0.5f,0.5f);
    sceGxmSetViewportEnable(ctx,SCE_GXM_VIEWPORT_DISABLED);
    sceGxmSetFrontDepthFunc(ctx,SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetBackDepthFunc(ctx,SCE_GXM_DEPTH_FUNC_ALWAYS);
    sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_ENABLED);
    sceGxmSetBackDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_ENABLED);
    if(reference_clear) {
        sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_DISABLED);
        sceGxmSetBackDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_DISABLED);
    }
    const float rz=reference_clear?0.0f:reference;
    const float clear[3][4]={{-128,-128,rz,1},{512,-128,rz,1},{-128,512,rz,1}};
    draw(clear,blue);
    sceGxmSetViewportEnable(ctx,viewport?SCE_GXM_VIEWPORT_ENABLED:SCE_GXM_VIEWPORT_DISABLED);
    sceGxmSetFrontDepthFunc(ctx,func);sceGxmSetBackDepthFunc(ctx,func);
    sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_DISABLED);
    sceGxmSetBackDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_DISABLED);
    draw(p,red);
    CHECK(sceGxmEndScene(ctx,NULL,NULL));sceGxmFinish(ctx);
    logline("DEPTH_RAW first8=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",depth_words[0],depth_words[1],depth_words[2],depth_words[3],depth_words[4],depth_words[5],depth_words[6],depth_words[7]);
    unsigned red_count=0,blue_count=0,other_count=0;uint32_t hash=2166136261u;
    for(int i=0;i<SIDE*SIDE;i++) {
        const unsigned char *q=color_mem+4*i;
        if(q[0]>240&&q[1]<16&&q[2]<16) red_count++;
        else if(q[2]>240&&q[0]<16&&q[1]<16) blue_count++;
        else other_count++;
        for(int k=0;k<4;k++) hash=(hash^q[k])*16777619u;
    }
    logline("COUNTS red=%u blue=%u other=%u fnv1a=%08x\n",red_count,blue_count,other_count,hash);
    for(int y=0;y<8;y++) {
        char row[128];int n=snprintf(row,sizeof(row),"ROW y=%02d",sample[y]);
        for(int x=0;x<8;x++) {const unsigned char *q=color_mem+4*(sample[y]*SIDE+sample[x]);n+=snprintf(row+n,sizeof(row)-n," %02x%02x%02x%02x",q[0],q[1],q[2],q[3]);}
        logline("%s\n",row);
    }
    { /* Save the full framebuffer for every comparison, not only coverage. */
        char path[128];snprintf(path,sizeof(path),DIR "/case-%03d.ppm",id);
        FILE *f=fopen(path,"wb");if(!f) {logline("IMAGE_WRITE_ERROR %s\n",path);api_errors++;}
        else {int ok=fprintf(f,"P6\n64 64\n255\n")>0;
            for(int i=0;i<SIDE*SIDE;i++) if(fwrite(color_mem+4*i,1,3,f)!=3) ok=0;
            if(fclose(f)!=0)ok=0;
            if(!ok){logline("IMAGE_WRITE_ERROR %s\n",path);api_errors++;}}
    }
    logline("END %03d\n",id);
    sceIoSyncByFd(logfd,0);
    sceKernelPowerTick(0);
}
static void measure_range(const char *label,float z) {
    const float p[3][4]={{-128,-128,z,1},{512,-128,z,1},{-128,512,z,1}};
    record(label,0,p,SCE_GXM_DEPTH_FUNC_ALWAYS,"ALWAYS",0.0f);
    record(label,0,p,SCE_GXM_DEPTH_FUNC_GREATER,"GREATER",0.0f);
    record(label,0,p,SCE_GXM_DEPTH_FUNC_EQUAL,"EQUAL",z);
    uint32_t u=float_bits(z);
    record(label,0,p,SCE_GXM_DEPTH_FUNC_GREATER,"GREATER",from_bits(u-1));
    if(u<0x7f7fffffU) record(label,0,p,SCE_GXM_DEPTH_FUNC_LESS,"LESS",from_bits(u+1));
}
static void shutdown_gxm(void) {
    CHECK(sceGxmShaderPatcherReleaseFragmentProgram(patcher,fp));
    CHECK(sceGxmShaderPatcherReleaseVertexProgram(patcher,vp));
    CHECK(sceGxmShaderPatcherUnregisterProgram(patcher,ids[0]));
    CHECK(sceGxmShaderPatcherUnregisterProgram(patcher,ids[1]));
    CHECK(sceGxmShaderPatcherDestroy(patcher));CHECK(sceGxmDestroyRenderTarget(target));CHECK(sceGxmDestroyContext(ctx));
    for(int i=block_count-1;i>=0;i--) {
        if(blocks[i].mapping==1) CHECK(sceGxmUnmapMemory(blocks[i].base));
        if(blocks[i].mapping==2) CHECK(sceGxmUnmapVertexUsseMemory(blocks[i].base));
        if(blocks[i].mapping==3) CHECK(sceGxmUnmapFragmentUsseMemory(blocks[i].base));
        CHECK(sceKernelFreeMemBlock(blocks[i].uid));
    }
    CHECK(sceGxmTerminate());
}
int main(void) {
    psvDebugScreenInit();psvDebugScreenPrintf("GXM Depth Range Probe v1\nDo not suspend while testing.\n");
    sceIoMkdir("ux0:data",0777);sceIoMkdir(DIR,0777);
    logfd=sceIoOpen(DIR "/results.txt",SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
    if(logfd<0){psvDebugScreenPrintf("Cannot write results: %08x\n",(unsigned)logfd);sceKernelDelayThread(5000000);return 1;}
    logline("GXM_DEPTH_RANGE_PROBE version=1 title=ZRTEST001 size=64x64\nNo expected hardware result is assumed.\nSamples x=4,12,20,28,36,44,52,60; rows at the same y values.\nColors RGBA: red=probe passes, blue=reference remains.\nWBUFFER=disabled WCLAMP=disabled depth_write=disabled_for_probe force_store=enabled; DF32 raw words logged without assuming their encoding\n");
    SceKernelSystemSwVersion fw={0}; fw.size=sizeof(fw);
    int fw_result=sceKernelGetSystemSwVersion(&fw);
    logline("DEVICE model=%d firmware_result=%08x firmware=%s version=%08x\n",sceKernelGetModel(),(unsigned)fw_result,fw.versionString,(unsigned)fw.version);
    initialize();
    /* Sweep all positive binary32 exponents, then finite maxima and practical
     * values. Repeat with background-cleared reference depth to separate
     * reference vertex arithmetic from depth storage/comparison behavior. */
    for(reference_clear=0;reference_clear<2;reference_clear++) {
        for(int exponent=-149;exponent<=127;exponent++) {
            float z=ldexpf(1.0f,exponent);char name[96];
            snprintf(name,sizeof(name),"%s_pow2_%d",reference_clear?"clear":"draw",exponent);
            measure_range(name,z);
        }
        const uint32_t specials[]={0x3fa00000U,0x40000000U,0x477fff00U,0x47800000U,0x7f7ffffeU,0x7f7fffffU};
        for(unsigned j=0;j<sizeof(specials)/sizeof(specials[0]);j++) {
            char name[96];snprintf(name,sizeof(name),"%s_bits_%08x",reference_clear?"clear":"draw",specials[j]);
            measure_range(name,from_bits(specials[j]));
        }
    }
    shutdown_gxm();logline("DONE cases=%d io_errors=%d\n",case_id,api_errors);sceIoClose(logfd);logfd=-1;
    psvDebugScreenPrintf("\nDONE: %d cases\nLogs: " DIR "/\nPlease copy the entire folder.\nPress CROSS to exit.\n",case_id);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
    for(;;){SceCtrlData pad={0};sceCtrlPeekBufferPositive(0,&pad,1);if(pad.buttons&SCE_CTRL_CROSS)break;sceKernelDelayThread(100000);}
    return 0;
}
