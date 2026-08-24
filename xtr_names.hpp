#ifndef PTR2_XTR_NAMES_HPP
#define PTR2_XTR_NAMES_HPP

#include "xtr_internal.hpp"
#include "xtr_types.hpp"

#include <array>
#include <utility>

namespace ptr2::detail {

inline constexpr std::array<std::pair<const char*, s16>, 9> kOdTypeNames{{
    {"OD_NONE", format::OD_NONE},
    {"OD_COMMON", format::OD_COMMON},
    {"OD_VRAM", format::OD_VRAM},
    {"OD_SCENE", format::OD_SCENE},
    {"OD_DISPIN", format::OD_DISPIN},
    {"OD_VRAMCLR", format::OD_VRAMCLR},
    {"OD_FADE", format::OD_FADE},
    {"OD_END", format::OD_END},
    {"OD_MAX", format::OD_MAX},
}};

inline constexpr std::array<std::pair<const char*, u32>, 7> kAdrdFtypeNames{{
    {"AF_SPM", format::AF_SPM},
    {"AF_SPA", format::AF_SPA},
    {"AF_SPC", format::AF_SPC},
    {"AF_SPF", format::AF_SPF},
    {"AF_TM2", format::AF_TM2},
    {"AF_CL2", format::AF_CL2},
    {"AF_NONE", format::AF_NONE},
}};

inline constexpr std::array<std::pair<const char*, u32>, 7> kSceneTypeNames{{
    {"STE_MDL", format::STE_MDL},
    {"STE_ANI", format::STE_ANI},
    {"STE_ANIPOS", format::STE_ANIPOS},
    {"STE_CAM", format::STE_CAM},
    {"STE_TM2", format::STE_TM2},
    {"STE_CL2", format::STE_CL2},
    {"STE_MAX", format::STE_MAX},
}};

inline constexpr std::array<std::pair<const char*, s16>, 8> kDnumNames{{
    {"DNUM_NON", format::DNUM_NON},
    {"DNUM_SHOW", format::DNUM_SHOW},
    {"DNUM_DRAW", format::DNUM_DRAW},
    {"DNUM_VRAM0", format::DNUM_VRAM0},
    {"DNUM_VRAM1", format::DNUM_VRAM1},
    {"DNUM_VRAM2", format::DNUM_VRAM2},
    {"DNUM_ZBUFF", format::DNUM_ZBUFF},
    {"DNUM_END", format::DNUM_END},
}};

} // namespace ptr2::detail

#endif
