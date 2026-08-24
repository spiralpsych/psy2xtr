#ifndef PTR2_P3STR_FORMAT_HPP
#define PTR2_P3STR_FORMAT_HPP

#include "xtr_types.hpp"

namespace ptr2::format {

enum OD_TYPE : s16 {
    OD_NONE = 0,
    OD_COMMON,
    OD_VRAM,
    OD_SCENE,
    OD_DISPIN,
    OD_VRAMCLR,
    OD_FADE,
    OD_END,
    OD_MAX,
};

enum ADRD_FTYPE : u32 {
    AF_SPM = 0,
    AF_SPA,
    AF_SPC,
    AF_SPF,
    AF_TM2,
    AF_CL2,
    AF_NONE,
};

enum SCENE_TYPE_ENUM : u32 {
    STE_MDL = 0,
    STE_ANI,
    STE_ANIPOS,
    STE_CAM,
    STE_TM2,
    STE_CL2,
    STE_MAX,
};

enum DNUM_ENUM : s16 {
    DNUM_NON = 0,
    DNUM_SHOW = 1,
    DNUM_DRAW = 2,
    DNUM_VRAM0 = 4,
    DNUM_VRAM1 = 8,
    DNUM_VRAM2 = 16,
    DNUM_ZBUFF = 32,
    DNUM_END = 64,
};

#pragma pack(push, 1)

struct TRBOX_TR {
    u32 trpos;
    u32 read_pos;
    u32 press_size;
    u32 pad;
};

struct P3SRT_OD {
    s16 od_type;
    s16 first;
    u32 start; // 60 Hz timeline frame
    u32 end;
    s16 use;
    s16 draw;
    u32 pri;
    u32 pad1;
    u32 pad2;
    u32 adr;
};

struct P3STR {
    u32 read_size;
    u32 buf_size;
    u32 seek;
    u16 ODcnt;
    u16 channel;
    TRBOX_TR trbox_tr[16];
};

struct ADRD {
    u32 adrs;
    u32 handle;
    u32 ftype;
    s32 common;
};

struct P3STR_SD {
    u16 type;
    u16 first;
    u32 usrD;
    u32 usrDsize;
    u32 adrD;
    u32 adrDsize;
    u32 dataD;
    u32 dataDsize;
    u32 Dcnt;
};

struct SD_SCENE {
    u32 type;
    u32 start;
    s32 adr1num;
    s32 adr2num;
    u32 top;
    u32 end;
    u32 pad1;
    u32 pad2;
};

struct SD_DISPIN_SUB {
    u32 frame;
    u32 xp;
    u32 yp;
};

struct SD_DISPIN {
    u16 u;
    u16 v;
    u16 w;
    u16 h;
    u32 subDcnt;
    u32 subDadr;
};

struct SD_FADE_SUB {
    s32 frame;
    s32 alp;
};

struct SD_FADE {
    u8 r;
    u8 g;
    u8 b;
    u8 pad;
    s32 subDcnt;
    u32 subDadr;
};

struct P3STR_TRH {
    u32 trSize;
    u32 trAdr;
    u32 pad1;
    u32 pad2;
};

/* PackIntDecode skips the second word and starts LZSS at +8. */
struct PACK_INT_HEADER {
    u32 decode_size;
    u32 packed_size;
};

#pragma pack(pop)

static_assert(sizeof(TRBOX_TR) == 0x10);
static_assert(sizeof(P3SRT_OD) == 0x20);
static_assert(sizeof(P3STR) == 0x110);
static_assert(sizeof(ADRD) == 0x10);
static_assert(sizeof(P3STR_SD) == 0x20);
static_assert(sizeof(SD_SCENE) == 0x20);
static_assert(sizeof(SD_DISPIN_SUB) == 0x0C);
static_assert(sizeof(SD_DISPIN) == 0x10);
static_assert(sizeof(SD_FADE_SUB) == 0x08);
static_assert(sizeof(SD_FADE) == 0x0C);
static_assert(sizeof(P3STR_TRH) == 0x10);
static_assert(sizeof(PACK_INT_HEADER) == 0x08);

} // namespace ptr2::format

#endif // PTR2_P3STR_FORMAT_HPP
