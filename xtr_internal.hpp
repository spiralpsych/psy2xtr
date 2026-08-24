#ifndef PTR2_XTR_INTERNAL_HPP
#define PTR2_XTR_INTERNAL_HPP

#include "xtr.hpp"
#include "xtr_types.hpp"

#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ptr2::detail {

namespace fs = std::filesystem;
using Bytes = std::vector<u8>;

struct ResourceEntry {
    u32 index = 0;
    u32 adrs = 0;
    u32 slot_size = 0;
    u32 handle = 0;
    u32 ftype = 0;
    s32 common = -1;
    std::string filename;
};

struct ConfigP3srtOd {
    u32 index = 0;
    s16 od_type = format::OD_NONE;
    s16 first = 0;
    u32 start = 0;
    u32 end = 0;
    s16 use = format::DNUM_NON;
    s16 draw = format::DNUM_NON;
    u32 pri = 0;
    u32 pad1 = 0;
    u32 pad2 = 0;
    u8 clear_r = 0;
    u8 clear_g = 0;
    u8 clear_b = 0;
    u8 clear_a = 0;
    u32 adr = 0;
    std::string data_ref;
};

struct ConfigSdScene {
    u32 index = 0;
    u32 type = format::STE_MDL;
    u32 start = 0;
    s32 adr1num = 0;
    s32 adr2num = 0;
    u32 top = 0;
    u32 end = 0;
    u32 pad1 = 0;
    u32 pad2 = 0;
    std::map<std::string, std::string> references;
    bool raw_adr1 = false;
    bool raw_adr2 = false;
};

struct ConfigResource {
    u32 index = 0;
    int data_order = -1;
    u32 handle = 0;
    u32 ftype = format::AF_NONE;
    s32 common = -1;
    std::string path;
    std::string common_path;
};

struct ConfigVramUsr {
    std::string texture_path;
    u32 selector = 0;
};

struct ConfigFadeSub {
    s32 frame = 0;
    s32 alpha = 0;
};

struct ConfigSection {
    u32 index = 0;
    u32 trbox_index = 0;
    std::string name;
    bool streamed = false;
    u64 stream_frame = 0;
    u16 stream_lane = 0;
    u32 trpos = 0;
    u32 pad = 0;
    u16 type = format::OD_NONE;
    u16 first = 0;
    u32 usrDsize = 0;
    u32 Dcnt = 0;
    bool has_p3str_sd = false;
    std::map<u32, u32> usrD_words;
    std::vector<ConfigVramUsr> vram_usr;
    bool has_fade = false;
    u8 fade_r = 0;
    u8 fade_g = 0;
    u8 fade_b = 0;
    std::vector<ConfigFadeSub> fade_subs;
    std::vector<ConfigSdScene> scenes;
    std::vector<ConfigResource> resources;
};

struct XtrConfig {
    u32 read_size = 0;
    u32 buf_size = 0;
    std::vector<ConfigP3srtOd> p3srt_od;
    std::vector<ConfigSection> sections;
};

struct BuiltSection {
    SectionInfo info;
    Bytes unpacked;
    Bytes wrapped;
};

struct JoinedStream {
    Bytes tail;
    u64 frame_count = 0;
    u16 channel_count = 0;
};

struct AudioOnlyStream {
    Bytes audio;
    u64 frame_count = 0;
};

struct StreamedSectionInfo {
    u64 start_packet = 0;
    u64 frame = 0;
    u16 lane = 0;
    u32 trpos = 0;
    Bytes unpacked;
};

struct LogicalSection {
    std::string name;
    std::string directory;
    bool streamed = false;
    u32 trbox_index = 0;
    u64 stream_frame = 0;
    u16 stream_lane = 0;
    u64 stream_packet = 0;
    u32 trpos = 0;
    Bytes unpacked;
    std::vector<ResourceEntry> resources;
};

std::string hex_value(u64 value);
size_t checked_size(u64 value, const char* name);
u32 checked_u32(u64 value, const char* name);
u64 align_up(u64 value, u64 alignment);
void require_range(const Bytes& data, u64 offset, u64 size, const std::string& what);
u16 read_u16(const Bytes& data, u64 offset);
u32 read_u32(const Bytes& data, u64 offset);
s16 read_i16(const Bytes& data, u64 offset);
s32 read_i32(const Bytes& data, u64 offset);
void write_u16(Bytes& data, u64 offset, u16 value);
void write_u32(Bytes& data, u64 offset, u32 value);
void write_i16(Bytes& data, u64 offset, s16 value);
void write_i32(Bytes& data, u64 offset, s32 value);
Bytes slice(const Bytes& data, u64 offset, u64 size);
Bytes read_file(const fs::path& path);
void write_file(const fs::path& path, const Bytes& data);
void prepare_output_directory(const fs::path& path, bool force);
void prepare_output_file(const fs::path& path, bool force);

Bytes lzss_decompress_block(const Bytes& payload, u32 output_size);
Bytes lzss_compress_block(const Bytes& input);

std::vector<StreamedSectionInfo> parse_streamed_sections(const Bytes& tail, u16 channel_count);
ParsedXtr parse_xtr_data(const Bytes& data);

bool parse_resource_section_table(const Bytes& raw, std::vector<ResourceEntry>& resources);
bool parse_resource_section(const Bytes& raw, std::vector<ResourceEntry>& resources);
Bytes rebuild_resource_section(const fs::path& input_dir, const ConfigSection& section);

XtrConfig read_config(const fs::path& path);
std::vector<LogicalSection> collect_logical_sections(const ParsedXtr& parsed);
void write_config(const fs::path& path, const ParsedXtr& parsed);

void extract_audio_stream(const Bytes& tail, u16 channel_count, u64 frame_count,
                          const fs::path& output_dir);
AudioOnlyStream read_audio_stream(const fs::path& input_dir);
JoinedStream build_stream_from_sections(
    const AudioOnlyStream& audio,
    const std::vector<std::pair<const ConfigSection*, const Bytes*>>& streamed);

Bytes make_section(const SectionInfo& info, const Bytes& unpacked);

} // namespace ptr2::detail

#endif
