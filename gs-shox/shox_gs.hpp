#pragma once
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <dlfcn.h>
namespace shoxgs {
inline void (*gif)(int,const void*,unsigned);
inline void (*sync)(void*);
inline void (*load)(const void*);
inline void (*next)();
inline const void *(*scanout)(const uint64_t*,unsigned*,unsigned*);
inline void (*reg)(unsigned,unsigned long long);
inline void start() {
 const char *path=std::getenv("SHOX_GS_LIBRARY");
 if (!path) return;
 auto h=dlopen(path, RTLD_NOW|RTLD_LOCAL);
 if (!h) {std::fprintf(stderr,"[shox-gs] %s\n",dlerror());std::exit(2);}
 auto init=reinterpret_cast<bool(*)()>(dlsym(h,"shoxgs_init"));
 gif=reinterpret_cast<decltype(gif)>(dlsym(h,"shoxgs_gif"));
 sync=reinterpret_cast<decltype(sync)>(dlsym(h,"shoxgs_sync"));
 load=reinterpret_cast<decltype(load)>(dlsym(h,"shoxgs_load"));
 next=reinterpret_cast<decltype(next)>(dlsym(h,"shoxgs_next"));
 reg=reinterpret_cast<decltype(reg)>(dlsym(h,"shoxgs_reg"));
 if (std::getenv("SHOX_HD")) scanout=reinterpret_cast<decltype(scanout)>(dlsym(h,"shoxgs_scanout"));
 if (!init || !gif || !sync || !load || !next || !reg || !init()) {std::fputs("[shox-gs] initialization failed\n",stderr);std::exit(2);}
 std::fputs("[shox-gs] parallel GS ready\n",stderr);
}
}
