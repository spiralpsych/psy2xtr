#include "xtr_internal.hpp"

#include <algorithm>
#include <numeric>

namespace ptr2::detail {

namespace {

constexpr u32 kTransferPayloadSize = kChannelBlockSize - sizeof(format::P3STR_TRH);

u64 stream_packet_offset(u64 packet, u16 lane_count, u64 frame_size) {
    const u64 frame = packet / lane_count;
    const u64 lane = packet % lane_count;
    return (frame * frame_size) + ((lane + 2) * kChannelBlockSize);
}

u64 p3str_sd_total_size(const Bytes& section) {
    if (section.size() < sizeof(format::P3STR_SD)) {
        throw std::runtime_error("stream transfer is smaller than P3STR_SD");
    }

    u64 end = sizeof(format::P3STR_SD);
    const auto include_range = [&](u64 offset_field, u64 size_field) {
        const u32 offset = read_u32(section, offset_field);
        const u32 size = read_u32(section, size_field);
        if (size != 0) {
            end = std::max(end, static_cast<u64>(offset) + size);
        }
    };
    include_range(0x04, 0x08); // usrD
    include_range(0x0C, 0x10); // adrD
    include_range(0x14, 0x18); // dataD
    return align_up(end, 0x10);
}

} // namespace

std::vector<StreamedSectionInfo> parse_streamed_sections(const Bytes& tail, u16 channel_count) {
    std::vector<StreamedSectionInfo> sections;
    if (channel_count <= 2) {
        return sections;
    }

    const u16 lane_count = channel_count - 2;
    const u64 frame_size = static_cast<u64>(channel_count) * kChannelBlockSize;
    if (tail.size() % frame_size != 0) {
        throw std::runtime_error("stream tail is not divisible by its frame size");
    }
    const u64 frame_count = tail.size() / frame_size;
    const u64 packet_count = frame_count * lane_count;

    for (u64 packet = 0; packet < packet_count;) {
        const u64 offset = stream_packet_offset(packet, lane_count, frame_size);
        const u32 size = read_u32(tail, offset + 0x00);
        const u32 address = read_u32(tail, offset + 0x04);
        const u32 pad1 = read_u32(tail, offset + 0x08);
        const u32 pad2 = read_u32(tail, offset + 0x0C);
        if (size == 0) {
            if (address != 0 || pad1 != 0 || pad2 != 0) {
                throw std::runtime_error("empty transfer packet has a nonzero header");
            }
            ++packet;
            continue;
        }
        if (size > kTransferPayloadSize || address == 0 || pad1 != 0 || pad2 != 0) {
            throw std::runtime_error("invalid P3STR transfer packet");
        }

        StreamedSectionInfo section;
        section.start_packet = packet;
        section.frame = packet / lane_count;
        section.lane = static_cast<u16>(packet % lane_count);
        section.trpos = address;

        u32 next_address = section.trpos;
        while (packet < packet_count) {
            const u64 current = stream_packet_offset(packet, lane_count, frame_size);
            const u32 chunk_size = read_u32(tail, current + 0x00);
            const u32 chunk_address = read_u32(tail, current + 0x04);
            const u32 chunk_pad1 = read_u32(tail, current + 0x08);
            const u32 chunk_pad2 = read_u32(tail, current + 0x0C);

            if (chunk_size == 0 || chunk_address != next_address) {
                break;
            }
            if (chunk_size > kTransferPayloadSize || chunk_pad1 != 0 || chunk_pad2 != 0) {
                throw std::runtime_error("invalid continued P3STR transfer packet");
            }

            const Bytes chunk = slice(tail, current + sizeof(format::P3STR_TRH), chunk_size);
            section.unpacked.insert(section.unpacked.end(), chunk.begin(), chunk.end());

            next_address =
                checked_u32(static_cast<u64>(next_address) + chunk_size, "stream transfer address");
            ++packet;

            if (section.unpacked.size() >= sizeof(format::P3STR_SD)) {
                const u64 expected_size = p3str_sd_total_size(section.unpacked);
                if (section.unpacked.size() > expected_size) {
                    throw std::runtime_error("P3STR transfer exceeds its declared section size");
                }
                if (section.unpacked.size() == expected_size) {
                    break;
                }
            }
        }

        if (section.unpacked.size() < sizeof(format::P3STR_SD)) {
            throw std::runtime_error("P3STR transfer ended before its section header");
        }
        const u64 expected_size = p3str_sd_total_size(section.unpacked);
        if (section.unpacked.size() != expected_size) {
            throw std::runtime_error("P3STR transfer ended before its declared section size");
        }

        sections.push_back(std::move(section));
    }

    return sections;
}

ParsedXtr parse_xtr_data(const Bytes& data) {
    if (data.size() < kP3strBaseSize) {
        throw std::runtime_error("parse_xtr_data: file is smaller than P3STR");
    }

    ParsedXtr parsed;
    parsed.read_size = read_u32(data, 0x00);
    parsed.buf_size = read_u32(data, 0x04);
    parsed.seek = read_u32(data, 0x08);
    parsed.ODcnt = read_u16(data, 0x0C);

    const u16 header_channel = read_u16(data, 0x0E);
    // files with a zero channel field are played as six-channel streams.
    parsed.channel = (header_channel != 0) ? header_channel : 6;
    if (parsed.channel > 32) {
        throw std::runtime_error("parse_xtr_data: unsupported channel count");
    }

    /* CdctrlXTRset always reads the first sector, then read_size - 0x800. */
    const u64 header_size = std::max<u64>(kSectorSize, parsed.read_size);
    if (header_size > data.size()) {
        throw std::runtime_error("parse_xtr_data: P3STR read_size runs past file");
    }
    parsed.header = slice(data, 0, header_size);

    const u64 od_end = kP3strBaseSize + (static_cast<u64>(parsed.ODcnt) * sizeof(format::P3SRT_OD));
    if (od_end > parsed.header.size()) {
        throw std::runtime_error("parse_xtr_data: P3SRT_OD table runs past loaded header");
    }

    const u64 frame_size = static_cast<u64>(parsed.channel) * kChannelBlockSize;

    /* BgmSeek rounds down to lcm(4, channel) / channel frames. */
    const u32 seek_step = 4 / std::gcd<u32>(4, parsed.channel);
    const u32 runtime_seek = parsed.seek - (parsed.seek % seek_step);
    const u64 tail_offset = static_cast<u64>(runtime_seek) * frame_size;
    if (tail_offset < header_size || tail_offset > data.size()) {
        throw std::runtime_error("parse_xtr_data: stream seek runs past file");
    }

    for (u32 i = 0; i < kTrboxCount; i++) {
        u64 entry = kTrboxOffset + (i * kTrboxSize);

        SectionInfo section;
        section.index = i;
        section.trpos = read_u32(data, entry + 0x00);
        section.read_pos = read_u32(data, entry + 0x04);
        section.press_size = read_u32(data, entry + 0x08);
        section.pad = read_u32(data, entry + 0x0C);

        if (section.press_size == 0) {
            continue;
        }
        const u64 section_end = static_cast<u64>(section.read_pos) + section.press_size;
        if (section.read_pos % kSectorSize != 0 || section.press_size % kSectorSize != 0 ||
            section.read_pos < header_size || section_end > tail_offset) {
            throw std::runtime_error("parse_xtr_data: TRBOX_TR " + std::to_string(i) +
                                     " is outside the packed area");
        }

        section.slot = slice(data, section.read_pos, section.press_size);
        if (section.slot.size() < sizeof(format::PACK_INT_HEADER)) {
            throw std::runtime_error("parse_xtr_data: TRBOX_TR " + std::to_string(i) +
                                     " packed data has no header");
        }

        section.decode_size = read_u32(section.slot, 0x00);
        section.packed_size = read_u32(section.slot, 0x04);
        if (section.packed_size < sizeof(format::PACK_INT_HEADER) ||
            section.packed_size > section.press_size) {
            throw std::runtime_error("parse_xtr_data: TRBOX_TR " + std::to_string(i) +
                                     " has an invalid packed size");
        }

        const u32 payload_size = section.packed_size - sizeof(format::PACK_INT_HEADER);
        const Bytes payload = slice(section.slot, sizeof(format::PACK_INT_HEADER), payload_size);
        section.unpacked = lzss_decompress_block(payload, section.decode_size);
        parsed.sections.push_back(std::move(section));
    }

    std::vector<const SectionInfo*> sections_by_position;
    for (const SectionInfo& section : parsed.sections) {
        sections_by_position.push_back(&section);
    }
    std::sort(sections_by_position.begin(), sections_by_position.end(),
              [](const SectionInfo* left, const SectionInfo* right) {
                  return left->read_pos < right->read_pos;
              });
    for (size_t i = 1; i < sections_by_position.size(); ++i) {
        const SectionInfo& previous = *sections_by_position[i - 1];
        const SectionInfo& current = *sections_by_position[i];
        if (current.read_pos < static_cast<u64>(previous.read_pos) + previous.press_size) {
            throw std::runtime_error("parse_xtr_data: packed sections overlap");
        }
    }

    if ((data.size() - tail_offset) % frame_size != 0) {
        throw std::runtime_error("parse_xtr_data: stream tail has a partial frame");
    }
    parsed.tail = slice(data, tail_offset, data.size() - tail_offset);
    parsed.frame_count = parsed.tail.size() / frame_size;
    return parsed;
}

} // namespace ptr2::detail
