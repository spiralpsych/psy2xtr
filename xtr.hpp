#ifndef PTR2_XTR_HPP
#define PTR2_XTR_HPP

#include "p3str_format.hpp"
#include "xtr_types.hpp"

#include <filesystem>
#include <vector>

namespace ptr2 {

inline constexpr u32 kSectorSize = 0x800;
inline constexpr u32 kChannelBlockSize = 0x200;
inline constexpr u32 kTrboxCount = 16;
inline constexpr u32 kTrboxOffset = 0x10;
inline constexpr u32 kTrboxSize = 0x10;
inline constexpr u32 kP3strBaseSize = 0x110;

struct SectionInfo {
    u32 index = 0;
    u32 trpos = 0;
    u32 read_pos = 0;
    u32 press_size = 0;
    u32 pad = 0;
    u32 decode_size = 0;
    u32 packed_size = 0;
    std::vector<u8> slot;
    std::vector<u8> unpacked;
};

struct ParsedXtr {
    u32 read_size = 0;
    u32 buf_size = 0;
    u32 seek = 0;
    u16 ODcnt = 0;
    u16 channel = 0;
    u64 frame_count = 0;
    std::vector<u8> header;
    std::vector<SectionInfo> sections;
    std::vector<u8> tail;
};

void print_info(const std::filesystem::path& input);
void extract_xtr(const std::filesystem::path& input, const std::filesystem::path& output_dir,
                 bool force);
void build_xtr(const std::filesystem::path& input_dir, const std::filesystem::path& output,
               bool force);
bool compare_files(const std::filesystem::path& first, const std::filesystem::path& second,
                   bool verbose = true);

} // namespace ptr2

#endif // PTR2_XTR_HPP
