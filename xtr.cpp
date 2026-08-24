#include "xtr.hpp"
#include "xtr_internal.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <numeric>
#include <tuple>

namespace fs = std::filesystem;

namespace ptr2 {

using namespace detail;

namespace {

bool built_section_index_less(const BuiltSection& left, const BuiltSection& right) {
    return left.info.index < right.info.index;
}

} // namespace

void print_info(const fs::path& input_path) {
    const Bytes data = read_file(input_path);
    const ParsedXtr parsed = parse_xtr_data(data);

    printf("File: %s\n", input_path.string().c_str());
    printf("P3STR::read_size: %s\n", hex_value(parsed.read_size).c_str());
    printf("P3STR::buf_size: %s\n", hex_value(parsed.buf_size).c_str());
    printf("P3STR::ODcnt: %u\n", parsed.ODcnt);

    const u16 header_channel = read_u16(parsed.header, 0x0E);
    printf("P3STR::channel: %u", header_channel);
    if (header_channel == 0) {
        printf(" (runtime: 6)");
    }
    printf("\n");

    printf("P3STR::seek: %s\n", hex_value(parsed.seek).c_str());

    const u64 frame_size = static_cast<u64>(parsed.channel) * kChannelBlockSize;
    const u32 seek_step = 4 / std::gcd<u32>(4, parsed.channel);
    const u32 runtime_seek = parsed.seek - (parsed.seek % seek_step);

    printf("Stream frame size: %s\n", hex_value(frame_size).c_str());
    printf("Stream offset: %s\n", hex_value(static_cast<u64>(runtime_seek) * frame_size).c_str());
    printf("Stream frames: %llu\n", static_cast<unsigned long long>(parsed.frame_count));

    for (const SectionInfo& section : parsed.sections) {
        std::vector<ResourceEntry> resources;
        bool has_resources = parse_resource_section(section.unpacked, resources);

        printf("TRBOX_TR %02u: memory %s, file %s, slot %s, packed %s, decoded %s, resources %zu\n",
               section.index, hex_value(section.trpos).c_str(), hex_value(section.read_pos).c_str(),
               hex_value(section.press_size).c_str(), hex_value(section.packed_size).c_str(),
               hex_value(section.decode_size).c_str(), has_resources ? resources.size() : 0);
    }
}

void extract_xtr(const fs::path& input_path, const fs::path& output_path, bool force) {
    const fs::path& output_dir = output_path;

    const Bytes data = read_file(input_path);
    const ParsedXtr parsed = parse_xtr_data(data);
    prepare_output_directory(output_dir, force);

    write_config(output_dir / "xtr.txt", parsed);
    printf("Config: xtr.txt\n");
    printf("Stream: %u channels, %llu frames\n", parsed.channel,
           static_cast<unsigned long long>(parsed.frame_count));

    std::vector<LogicalSection> sections = collect_logical_sections(parsed);
    for (const LogicalSection& section : sections) {
        fs::path files_dir = output_dir / fs::path(section.directory) / "files";
        fs::create_directories(files_dir);
        size_t written = 0;

        for (const ResourceEntry& resource : section.resources) {
            if ((resource.adrs == 0) || (resource.common >= 0)) {
                continue;
            }

            write_file(files_dir / resource.filename,
                       slice(section.unpacked, resource.adrs, resource.slot_size));
            written++;
        }

        printf("%s section %s: %zu resource file(s)\n", section.streamed ? "Streamed" : "Initial",
               section.name.c_str(), written);
    }

    extract_audio_stream(parsed.tail, parsed.channel, parsed.frame_count, output_dir / "stream");
    printf("Extracted to: %s\n", output_path.string().c_str());
}

void build_xtr(const fs::path& input_path, const fs::path& output_path, bool force) {
    const fs::path& input_dir = input_path;
    const fs::path& output_file = output_path;

    XtrConfig config = read_config(input_dir / "xtr.txt");
    const AudioOnlyStream audio = read_audio_stream(input_dir);
    const u64 runtime_header_end =
        kP3strBaseSize + static_cast<u64>(config.p3srt_od.size()) * sizeof(format::P3SRT_OD);
    if (config.read_size < runtime_header_end || config.buf_size < config.read_size) {
        throw std::runtime_error("P3STR header does not fit in the runtime buffer");
    }

    std::vector<Bytes> unpacked(config.sections.size());
    std::vector<BuiltSection> built_sections;
    std::vector<std::pair<const ConfigSection*, const Bytes*>> streamed_sections;

    for (size_t i = 0; i < config.sections.size(); i++) {
        const ConfigSection& section_config = config.sections[i];
        unpacked[i] = rebuild_resource_section(input_dir, section_config);
        if (section_config.trpos < runtime_header_end) {
            throw std::runtime_error("section '" + section_config.name +
                                     "' overlaps the runtime header/OD table");
        }
        const u64 memory_end = static_cast<u64>(section_config.trpos) + unpacked[i].size();
        if (memory_end > config.buf_size) {
            throw std::runtime_error("section '" + section_config.name +
                                     "' exceeds P3STR::buf_size");
        }

        if (section_config.streamed) {
            streamed_sections.emplace_back(&section_config, &unpacked[i]);
            continue;
        }

        SectionInfo info;
        info.index = section_config.trbox_index;
        info.trpos = section_config.trpos;
        info.pad = section_config.pad;

        Bytes wrapped = make_section(info, unpacked[i]);
        built_sections.push_back({info, unpacked[i], std::move(wrapped)});
    }

    const JoinedStream stream = build_stream_from_sections(audio, streamed_sections);

    Bytes header(config.read_size, 0);
    write_u32(header, 0x00, config.read_size);
    write_u32(header, 0x04, config.buf_size);
    write_u32(header, 0x08, 0);
    write_u16(header, 0x0C, static_cast<u16>(config.p3srt_od.size()));
    write_u16(header, 0x0E, stream.channel_count);

    for (const ConfigP3srtOd& od : config.p3srt_od) {
        u64 entry = 0x110 + (static_cast<u64>(od.index) * 0x20);
        write_i16(header, entry + 0x00, od.od_type);
        write_i16(header, entry + 0x02, od.first);
        write_u32(header, entry + 0x04, od.start);
        write_u32(header, entry + 0x08, od.end);
        write_i16(header, entry + 0x0C, od.use);
        write_i16(header, entry + 0x0E, od.draw);
        write_u32(header, entry + 0x10, od.pri);
        write_u32(header, entry + 0x14, od.pad1);
        write_u32(header, entry + 0x18, od.pad2);
        write_u32(header, entry + 0x1C, od.adr);
    }

    std::sort(built_sections.begin(), built_sections.end(), built_section_index_less);

    for (const BuiltSection& section : built_sections) {
        u64 entry = kTrboxOffset + (static_cast<u64>(section.info.index) * kTrboxSize);
        write_u32(header, entry + 0x00, section.info.trpos);
        write_u32(header, entry + 0x04, 0);
        write_u32(header, entry + 0x08, 0);
        write_u32(header, entry + 0x0C, section.info.pad);
    }

    std::vector<const BuiltSection*> memory_order;
    for (const BuiltSection& section : built_sections) {
        memory_order.push_back(&section);
    }
    std::sort(memory_order.begin(), memory_order.end(),
              [](const BuiltSection* left, const BuiltSection* right) {
                  return left->info.trpos < right->info.trpos;
              });
    for (size_t i = 0; i < memory_order.size(); ++i) {
        const BuiltSection& section = *memory_order[i];
        if (section.info.trpos < runtime_header_end) {
            throw std::runtime_error("initial section " + std::to_string(section.info.index) +
                                     " overlaps the header/OD table");
        }
        const u64 section_end = static_cast<u64>(section.info.trpos) + section.unpacked.size();
        const u64 limit =
            i + 1 < memory_order.size() ? memory_order[i + 1]->info.trpos : config.buf_size;
        if (section_end > limit) {
            throw std::runtime_error("initial section " + std::to_string(section.info.index) +
                                     " overlaps the next section or buffer boundary");
        }
    }

    // TRBOX file order is independent of the sections' runtime address order.
    Bytes output = header;
    for (const BuiltSection& section : built_sections) {
        output.resize(checked_size(align_up(output.size(), kSectorSize), "section alignment"), 0);

        const u32 read_pos = checked_u32(output.size(), "TRBOX read_pos");
        u64 entry = kTrboxOffset + (static_cast<u64>(section.info.index) * kTrboxSize);

        write_u32(output, entry + 0x04, read_pos);
        write_u32(output, entry + 0x08, checked_u32(section.wrapped.size(), "TRBOX press_size"));
        output.insert(output.end(), section.wrapped.begin(), section.wrapped.end());
    }

    const u64 frame_size = static_cast<u64>(stream.channel_count) * kChannelBlockSize;
    const u32 seek_step = 2;
    const u64 stream_alignment = frame_size * seek_step;

    output.resize(checked_size(align_up(output.size(), stream_alignment), "stream alignment"), 0);
    const u32 seek_frame = checked_u32(output.size() / frame_size, "stream seek frame");
    write_u32(output, 0x08, seek_frame);
    output.insert(output.end(), stream.tail.begin(), stream.tail.end());

    const ParsedXtr verified = parse_xtr_data(output);
    if (verified.tail != stream.tail || verified.frame_count != stream.frame_count ||
        verified.channel != stream.channel_count) {
        throw std::runtime_error("internal verification failed for rebuilt stream");
    }

    std::map<u32, Bytes> expected_initial;
    for (const BuiltSection& section : built_sections) {
        expected_initial.emplace(section.info.index, section.unpacked);
    }
    for (const SectionInfo& section : verified.sections) {
        const auto found = expected_initial.find(section.index);
        if (found == expected_initial.end() || found->second != section.unpacked) {
            throw std::runtime_error("internal verification failed for TRBOX " +
                                     std::to_string(section.index));
        }
        expected_initial.erase(found);
    }
    if (!expected_initial.empty()) {
        throw std::runtime_error("internal verification failed: rebuilt TRBOX is missing");
    }

    const std::vector<StreamedSectionInfo> verified_streamed =
        parse_streamed_sections(verified.tail, verified.channel);
    if (verified_streamed.size() != streamed_sections.size()) {
        throw std::runtime_error("internal verification failed: streamed section count differs");
    }

    auto expected_streamed = streamed_sections;
    std::sort(expected_streamed.begin(), expected_streamed.end(),
              [](const auto& left, const auto& right) {
                  const ConfigSection& left_section = *left.first;
                  const ConfigSection& right_section = *right.first;
                  return std::tie(left_section.stream_frame, left_section.stream_lane) <
                         std::tie(right_section.stream_frame, right_section.stream_lane);
              });
    for (size_t i = 0; i < verified_streamed.size(); ++i) {
        const ConfigSection& expected = *expected_streamed[i].first;
        if (verified_streamed[i].frame != expected.stream_frame ||
            verified_streamed[i].lane != expected.stream_lane ||
            verified_streamed[i].trpos != expected.trpos ||
            verified_streamed[i].unpacked != *expected_streamed[i].second) {
            throw std::runtime_error("internal verification failed for streamed section '" +
                                     expected.name + "'");
        }
    }

    prepare_output_file(output_file, force);
    write_file(output_file, output);

    printf("Built and verified: %s\n", output_path.string().c_str());
    printf("Size: %s bytes\n", hex_value(output.size()).c_str());
    printf("Stream frames from audio.wp2: %llu\n",
           static_cast<unsigned long long>(stream.frame_count));
    printf("Stream channels regenerated from schedules: %u\n", stream.channel_count);
    printf("Stream starts at frame %s (offset %s)\n", hex_value(seek_frame).c_str(),
           hex_value(static_cast<u64>(seek_frame) * frame_size).c_str());
}

bool compare_files(const fs::path& first_path, const fs::path& second_path, bool verbose) {
    Bytes left = read_file(fs::path(first_path));
    Bytes right = read_file(fs::path(second_path));
    size_t common = std::min(left.size(), right.size());

    for (size_t offset = 0; offset < common; offset++) {
        if (left[offset] == right[offset]) {
            continue;
        }

        if (verbose) {
            printf("Files differ at %s: %s != %s\n", hex_value(offset).c_str(),
                   hex_value(left[offset]).c_str(), hex_value(right[offset]).c_str());
        }
        return false;
    }

    if (left.size() != right.size()) {
        if (verbose) {
            printf("Prefix matches, but sizes differ: %s vs %s\n", hex_value(left.size()).c_str(),
                   hex_value(right.size()).c_str());
        }
        return false;
    }

    if (verbose) {
        printf("Files are byte-identical (%s bytes).\n", hex_value(left.size()).c_str());
    }
    return true;
}

} // namespace ptr2
