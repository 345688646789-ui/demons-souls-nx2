/* v27: liartes' ppu_icall_site.h interface, served by this runtime's ps3_indirect_call. */
#ifndef PS3EMU_PPU_ICALL_SITE_H
#define PS3EMU_PPU_ICALL_SITE_H
#include <stdint.h>
#include "ps3emu/ps3_knob.h"
extern "C" void ps3_indirect_call(ppu_context* ctx);
typedef struct { uint32_t addr; void (*fn)(ppu_context*); } ps3_icall_slot;
inline unsigned g_icall_ok_gen = ~0u;
inline __thread int g_icall_site_depth = 0;
static inline int ps3_indirect_call_site(ppu_context* ctx, const void** site) { (void)site; ps3_indirect_call(ctx); return 0; }
#define PS3_ICALL_SITE(ctx) ps3_indirect_call(ctx)
#endif
