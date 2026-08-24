#include "xtr_internal.hpp"

#include <cstdio>
#include <cstring>

namespace ptr2::detail {

Bytes make_section(const SectionInfo& info, const Bytes& unpacked) {
    printf("Compressing section %02u (%s bytes)...\n", info.index,
           hex_value(unpacked.size()).c_str());

    Bytes compressed = lzss_compress_block(unpacked);
    const u32 block_size =
        checked_u32(compressed.size() + sizeof(format::PACK_INT_HEADER), "packed block size");
    // PackInt reads complete sectors even though packed_size excludes padding.
    const u32 slot_size = checked_u32(align_up(block_size, kSectorSize), "packed section slot");

    Bytes wrapped(slot_size, 0);
    write_u32(wrapped, 0x00, checked_u32(unpacked.size(), "decoded section size"));
    write_u32(wrapped, 0x04, block_size);
    memcpy(wrapped.data() + sizeof(format::PACK_INT_HEADER), compressed.data(), compressed.size());

    printf("  payload %s, packed %s, slot %s\n", hex_value(compressed.size()).c_str(),
           hex_value(block_size).c_str(), hex_value(slot_size).c_str());
    return wrapped;
}

} // namespace ptr2::detail
