#include "gs_interface.hpp"
#include "device.hpp"
#include "context.hpp"
#include <cstdlib>
#include <cstdio>
#include <cstring>
using namespace Vulkan;
using namespace ParallelGS;
namespace {
struct Engine {
 Context context;
 Device device;
 GSInterface gs;
};
Engine *engine;
constexpr size_t vram = 4 * 1024 * 1024;
}
extern "C" bool shoxgs_init() {
 if (engine) return true;
 if (!Context::init_loader(nullptr)) return false;
 engine = new Engine;
 auto &e = *engine;
 e.context.set_num_thread_indices(1);
 if (!e.context.init_instance_and_device(nullptr,0,nullptr,0,CONTEXT_CREATION_ENABLE_PUSH_DESCRIPTOR_BIT | CONTEXT_CREATION_ENABLE_DESCRIPTOR_BUFFER_BIT | CONTEXT_CREATION_ENABLE_DESCRIPTOR_HEAP_BIT)) return false;
 e.device.set_context(e.context);
 e.device.init_frame_contexts(3);
 GSOptions options{};
 options.super_sampled_textures=true;
 const char *value = std::getenv("SHOX_SSAA");
 if (value && std::strcmp(value, "2") == 0) options.super_sampling = SuperSampling::X2;
 if (value && std::strcmp(value, "4") == 0) options.super_sampling = SuperSampling::X4;
 if (value && std::strcmp(value, "8") == 0) options.super_sampling = SuperSampling::X8;
 if (value && std::strcmp(value,"16")==0) options.super_sampling=SuperSampling::X16;
 if (!e.gs.init(&e.device,options)) return false;
 Hacks hacks{}; hacks.allow_blend_demote=true; e.gs.set_hacks(hacks);
 return true;
}
extern "C" void shoxgs_gif(int path, const void *p, unsigned words) { engine->gs.gif_transfer(path-1,p,size_t(words)*16); }
extern "C" void shoxgs_sync(void *dst) { auto *p=engine->gs.map_vram_read(0,vram); memcpy(dst,p,vram); }
extern "C" void shoxgs_next() { engine->gs.flush(); engine->device.next_frame_context(); }
extern "C" void shoxgs_load(const void *p) { engine->gs.reset_context_state(); memcpy(engine->gs.map_vram_write(0,vram),p,vram);engine->gs.end_vram_write(0,vram); }
extern "C" void shoxgs_reg(unsigned r, unsigned long long v) {engine->gs.write_register(static_cast<RegisterAddr>(r),uint64_t(v));}

extern "C" const void *shoxgs_scanout(const uint64_t *registers, unsigned *width, unsigned *height) {
 auto &e=*engine;
 auto &priv=e.gs.get_priv_register_state();
 constexpr unsigned offsets[]={0,1,2,7,8,9,10,14};
 for (unsigned i=0;i<8;++i) priv.qwords_lo[2*offsets[i]]=registers[i];
 if (!priv.smode1.LC) { priv.smode1.CMOD=SMODE1Bits::CMOD_PAL; priv.smode1.LC=SMODE1Bits::LC_ANALOG; }
 VSyncInfo info{};
 info.phase=unsigned(registers[8])&1;
 info.force_progressive=true;
 info.anti_blur=true;
 info.adapt_to_internal_horizontal_resolution=true;
 info.raw_circuit_scanout=true;
 info.high_resolution_scanout=true;
 info.dst_layout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
 info.dst_stage=VK_PIPELINE_STAGE_2_TRANSFER_BIT;
 info.dst_access=VK_ACCESS_2_TRANSFER_READ_BIT;
 e.gs.flush();
 const auto result=e.gs.vsync(info);
 if (!result.image) return nullptr;
 const auto &image=*result.image;
 *width=image.get_width();
 *height=image.get_height();
 const bool fit = std::getenv("SHOX_FULLHD") && (*width!=1920 || *height!=1080);
 if (fit) { *width=1920; *height=1080; }
 const size_t bytes=size_t(*width)*(*height)*4;
 struct Readback { BufferHandle buffer; Fence done; size_t capacity=0; unsigned w=0,h=0; };
 static Readback slots[2];
 static unsigned index=0;
 static Readback *mapped=nullptr;
 if (mapped) {
     e.device.unmap_host_buffer(*mapped->buffer,MEMORY_ACCESS_READ_BIT);
     mapped=nullptr;
 }
 auto &write=slots[index]; auto &last=slots[index^1];
 index ^= 1;
 auto &buffer=write.buffer; auto &capacity=write.capacity;
 if(write.done) write.done->wait();
 write.w=*width;write.h=*height;
 if (bytes>capacity) {
  BufferCreateInfo create{};
  create.domain=BufferDomain::CachedHost;
  create.size=bytes;
  create.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  buffer=e.device.create_buffer(create);
  capacity=bytes;
 }
 auto cmd=e.device.request_command_buffer();
 VkBufferImageCopy region{};
 region.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
 region.imageExtent={*width,*height,1};
 const Image *transfer=&image;
 static ImageHandle presentation;
 if (fit) {
     if (!presentation) {
         auto info=ImageCreateInfo::immutable_2d_image(1920,1080,image.get_create_info().format);
         info.initial_layout=VK_IMAGE_LAYOUT_UNDEFINED;
         info.usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
         presentation=e.device.create_image(info);
     }
     cmd->image_barrier(*presentation,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT);
     cmd->blit_image(*presentation,image,{0,0,0},{1920,1080,1},{0,0,0},{int(image.get_width()),int(image.get_height()),1},0,0);
     cmd->image_barrier(*presentation,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
     transfer=presentation.get();
 }
 cmd->copy_image_to_buffer(*buffer,*transfer,1,&region);
 cmd->barrier(VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
 write.done.reset();
 e.device.submit(cmd,&write.done);
 auto &read = last.done && last.w==write.w && last.h==write.h ? last : write;
 read.done->wait();
 const void *pixels=e.device.map_host_buffer(*read.buffer,MEMORY_ACCESS_READ_BIT);
 mapped=&read;
 static unsigned printed=0;
 if (++printed%300==1) std::fprintf(stderr,"[shox-scanout] %ux%u, raster %ux%u, GS %ux%u, hires %d\n",*width,*height,image.get_width(),image.get_height(),result.internal_width,result.internal_height,int(result.high_resolution_scanout));
 return pixels;
}
