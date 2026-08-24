#include "xtr_internal.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace ptr2::detail {

void extract_audio_stream(const Bytes& tail, u16 channel_count, u64 frame_count,
                          const fs::path& output_dir) {
    if (channel_count < 2) {
        throw std::runtime_error("extract_audio_stream: stream has less than two audio channels");
    }

    fs::create_directories(output_dir);

    u64 frame_size = static_cast<u64>(channel_count) * kChannelBlockSize;
    u64 audio_frame_size = 2 * kChannelBlockSize;
    Bytes audio(static_cast<size_t>(frame_count * audio_frame_size));

    for (u64 frame = 0; frame < frame_count; frame++) {
        const u8* src = tail.data() + static_cast<size_t>(frame * frame_size);
        u8* dest = audio.data() + static_cast<size_t>(frame * audio_frame_size);
        memcpy(dest, src, static_cast<size_t>(audio_frame_size));
    }

    write_file(output_dir / "audio.wp2", audio);
}

AudioOnlyStream read_audio_stream(const fs::path& input_dir) {
    AudioOnlyStream stream;
    stream.audio = read_file(input_dir / "stream" / "audio.wp2");

    u64 audio_frame_size = 2 * kChannelBlockSize;
    if ((stream.audio.size() % audio_frame_size) != 0) {
        throw std::runtime_error("read_audio_stream: audio.wp2 has a partial 0x400-byte frame");
    }

    stream.frame_count = stream.audio.size() / audio_frame_size;
    return stream;
}

JoinedStream build_stream_from_sections(
    const AudioOnlyStream& audio,
    const std::vector<std::pair<const ConfigSection*, const Bytes*>>& streamed) {
    const u32 transfer_header_size = sizeof(format::P3STR_TRH);
    const u32 transfer_size = kChannelBlockSize - transfer_header_size;

    u32 data_channel_count = 0;
    for (const auto& item : streamed) {
        u32 count = static_cast<u32>(item.first->stream_lane) + 1;
        if (count > data_channel_count) {
            data_channel_count = count;
        }
    }

    u32 channel_count_32 = 2 + data_channel_count;
    if (channel_count_32 > std::numeric_limits<u16>::max()) {
        throw std::runtime_error("build_stream_from_sections: too many stream channels");
    }

    u16 channel_count = static_cast<u16>(channel_count_32);
    u64 frame_size = static_cast<u64>(channel_count) * kChannelBlockSize;
    Bytes tail(static_cast<size_t>(audio.frame_count * frame_size), 0);

    u64 audio_frame_size = 2 * kChannelBlockSize;
    for (u64 frame = 0; frame < audio.frame_count; frame++) {
        const u8* src = audio.audio.data() + static_cast<size_t>(frame * audio_frame_size);
        u8* dest = tail.data() + static_cast<size_t>(frame * frame_size);
        memcpy(dest, src, static_cast<size_t>(audio_frame_size));
    }

    if (streamed.empty()) {
        return {std::move(tail), audio.frame_count, channel_count};
    }

    u64 packet_count = audio.frame_count * data_channel_count;
    std::vector<bool> used(static_cast<size_t>(packet_count), false);

    for (const auto& item : streamed) {
        const ConfigSection& section = *item.first;
        const Bytes& data = *item.second;

        u64 packet = section.stream_frame * data_channel_count + section.stream_lane;
        u64 source = 0;
        u32 address = section.trpos;

        while (source < data.size()) {
            if (packet >= packet_count) {
                throw std::runtime_error("STREAM_SECTION '" + section.name +
                                         "' runs past audio.wp2");
            }
            if (used[static_cast<size_t>(packet)]) {
                throw std::runtime_error("STREAM_SECTION '" + section.name +
                                         "' overlaps another section");
            }
            used[static_cast<size_t>(packet)] = true;

            u64 frame = packet / data_channel_count;
            u64 lane = packet % data_channel_count;
            u64 dest = (frame * frame_size) + ((lane + 2) * kChannelBlockSize);
            u32 chunk_size = static_cast<u32>(std::min<u64>(transfer_size, data.size() - source));

            write_u32(tail, dest + 0x00, chunk_size);
            write_u32(tail, dest + 0x04, address);
            memcpy(tail.data() + static_cast<size_t>(dest + transfer_header_size),
                   data.data() + static_cast<size_t>(source), chunk_size);

            source += chunk_size;
            address += chunk_size;
            packet++;
        }
    }

    return {std::move(tail), audio.frame_count, channel_count};
}

} // namespace ptr2::detail
