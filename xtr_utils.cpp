#include "xtr_internal.hpp"

#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <system_error>

namespace ptr2::detail {

std::string hex_value(u64 value) {
    std::ostringstream output;
    output << "0x" << std::uppercase << std::hex << value;
    return output.str();
}

size_t checked_size(u64 value, const char* name) {
    if (value > std::numeric_limits<size_t>::max()) {
        throw std::runtime_error(std::string(name) + " is too large for this build");
    }
    return static_cast<size_t>(value);
}

u32 checked_u32(u64 value, const char* name) {
    if (value > std::numeric_limits<u32>::max()) {
        throw std::runtime_error(std::string(name) + " exceeds the XTR 32-bit limit");
    }
    return static_cast<u32>(value);
}

u64 align_up(u64 value, u64 alignment) {
    if (alignment == 0) {
        throw std::runtime_error("alignment cannot be zero");
    }
    const u64 remainder = value % alignment;
    if (remainder == 0) {
        return value;
    }
    const u64 add = alignment - remainder;
    if (value > std::numeric_limits<u64>::max() - add) {
        throw std::runtime_error("alignment overflow");
    }
    return value + add;
}

void require_range(const Bytes& data, u64 offset, u64 size, const std::string& what) {
    if (offset > data.size() || size > data.size() - offset) {
        throw std::runtime_error(what + " points outside the buffer");
    }
}

u16 read_u16(const Bytes& data, u64 offset) {
    require_range(data, offset, 2, "16-bit field at " + hex_value(offset));
    const size_t pos = checked_size(offset, "offset");
    return static_cast<u16>(data[pos]) | (static_cast<u16>(data[pos + 1]) << 8);
}

u32 read_u32(const Bytes& data, u64 offset) {
    require_range(data, offset, 4, "32-bit field at " + hex_value(offset));
    const size_t pos = checked_size(offset, "offset");
    return static_cast<u32>(data[pos]) | (static_cast<u32>(data[pos + 1]) << 8) |
           (static_cast<u32>(data[pos + 2]) << 16) | (static_cast<u32>(data[pos + 3]) << 24);
}

s16 read_i16(const Bytes& data, u64 offset) { return static_cast<s16>(read_u16(data, offset)); }

s32 read_i32(const Bytes& data, u64 offset) { return static_cast<s32>(read_u32(data, offset)); }

void write_u16(Bytes& data, u64 offset, u16 value) {
    require_range(data, offset, 2, "16-bit output field at " + hex_value(offset));
    const size_t pos = checked_size(offset, "offset");
    data[pos] = static_cast<u8>(value);
    data[pos + 1] = static_cast<u8>(value >> 8);
}

void write_u32(Bytes& data, u64 offset, u32 value) {
    require_range(data, offset, 4, "32-bit output field at " + hex_value(offset));
    const size_t pos = checked_size(offset, "offset");
    data[pos] = static_cast<u8>(value);
    data[pos + 1] = static_cast<u8>(value >> 8);
    data[pos + 2] = static_cast<u8>(value >> 16);
    data[pos + 3] = static_cast<u8>(value >> 24);
}

void write_i16(Bytes& data, u64 offset, s16 value) {
    write_u16(data, offset, static_cast<u16>(value));
}

void write_i32(Bytes& data, u64 offset, s32 value) {
    write_u32(data, offset, static_cast<u32>(value));
}

Bytes slice(const Bytes& data, u64 offset, u64 size) {
    require_range(data, offset, size, "byte range " + hex_value(offset) + "+" + hex_value(size));
    const auto begin = data.begin() + static_cast<std::ptrdiff_t>(checked_size(offset, "offset"));
    return Bytes(begin, begin + static_cast<std::ptrdiff_t>(checked_size(size, "size")));
}

Bytes read_file(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("cannot open file: " + path.string());
    }
    input.seekg(0, std::ios::end);
    const std::streamoff end = input.tellg();
    if (end < 0) {
        throw std::runtime_error("cannot determine file size: " + path.string());
    }
    input.seekg(0, std::ios::beg);
    Bytes data(static_cast<size_t>(end));
    if (!data.empty()) {
        input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
        if (!input) {
            throw std::runtime_error("cannot read file: " + path.string());
        }
    }
    return data;
}

void write_file(const fs::path& path, const Bytes& data) {
    if (!path.parent_path().empty()) {
        fs::create_directories(path.parent_path());
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw std::runtime_error("cannot create file: " + path.string());
    }
    if (!data.empty()) {
        output.write(reinterpret_cast<const char*>(data.data()),
                     static_cast<std::streamsize>(data.size()));
    }
    if (!output) {
        throw std::runtime_error("cannot write file: " + path.string());
    }
}

void prepare_output_directory(const fs::path& path, bool force) {
    std::error_code error;
    if (fs::exists(path, error)) {
        if (!force) {
            if (fs::is_directory(path, error) && fs::is_empty(path, error)) {
                return;
            }
            throw std::runtime_error("output path \"" + path.string() +
                                     "\" already exists (use --force)");
        }

        fs::remove_all(path, error);
        if (error) {
            throw std::runtime_error("failed to remove output path \"" + path.string() + "\"");
        }
    }

    fs::create_directories(path);
}

void prepare_output_file(const fs::path& path, bool force) {
    if (fs::exists(path) && !force) {
        throw std::runtime_error("output file \"" + path.string() +
                                 "\" already exists (use --force)");
    }
    if (!path.parent_path().empty()) {
        fs::create_directories(path.parent_path());
    }
}

} // namespace ptr2::detail
