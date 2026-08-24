#include "libs/lzss/lzss.h"
#include "xtr_internal.hpp"

namespace ptr2::detail {

Bytes lzss_decompress_block(const Bytes& input, u32 output_size) {
    Bytes ring_buffer(4096, 0);
    Bytes output(output_size, 0);

    if (output_size == 0) {
        return output;
    }

    lzss_decompress(12, 4, 2, 2, ring_buffer.data(), input.data(), static_cast<int>(input.size()),
                    output.data(), static_cast<int>(output.size()));
    return output;
}

Bytes lzss_compress_block(const Bytes& input) {
    if (input.empty()) {
        return Bytes();
    }

    u64 flag_bytes = (input.size() + 7) / 8;
    Bytes output(static_cast<size_t>(input.size() + flag_bytes), 0);
    Bytes ring_buffer(4096 + 18 - 1, 0);

    int output_size = lzss_compress(12, 4, 2, 2, ring_buffer.data(), input.data(),
                                    static_cast<int>(input.size()), output.data());
    if (output_size < 0) {
        throw std::runtime_error("lzss_compress_block: compression failed");
    }

    output.resize(static_cast<size_t>(output_size));
    return output;
}

} // namespace ptr2::detail
