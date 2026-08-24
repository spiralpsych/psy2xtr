#include "xtr_internal.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <set>

namespace ptr2::detail {

namespace {

constexpr u32 kResourceEntrySize = 0x10;
constexpr u32 kResourceNameSize = 32;

bool internal_name_info(u32 type, u32& name_offset, const char*& extension) {
    switch (type) {
    case 0: // SPM
        name_offset = 0x10;
        extension = ".spm";
        return true;
    case 1: // SPA
        name_offset = 0x18;
        extension = ".spa";
        return true;
    case 2: // SPC
        name_offset = 0x18;
        extension = ".spc";
        return true;
    default:
        return false;
    }
}

} // namespace

std::string extension_for_resource(u32 type, const Bytes* data = nullptr, u32 offset = 0) {
    static constexpr std::array<const char*, 7> extensions = {".spm", ".spa", ".spc", ".spf",
                                                              ".tm2", ".cl2", ".bin"};

    if (type < extensions.size()) {
        return extensions[type];
    }

    if (data != nullptr && static_cast<u64>(offset) + 4 <= data->size()) {
        const unsigned char* magic = data->data() + offset;

        if (std::memcmp(magic, "TIM2", 4) == 0) {
            return ".tm2";
        }
        if (std::memcmp(magic, "CLT2", 4) == 0) {
            return ".cl2";
        }
    }

    return ".bin";
}

std::string numbered_resource_filename(u32 index, u32 type, const Bytes* data = nullptr,
                                       u32 offset = 0) {
    char name[64];
    std::string extension = extension_for_resource(type, data, offset);
    snprintf(name, sizeof(name), "%03u%s", index, extension.c_str());
    return name;
}

std::string lower_ascii(std::string text) {
    for (char& character : text) {
        if (character >= 'A' && character <= 'Z') {
            character += 'a' - 'A';
        }
    }
    return text;
}

bool reserve_filename(const std::string& name, std::set<std::string>& used_names) {
    return used_names.insert(lower_ascii(name)).second;
}

std::string read_internal_resource_name(const Bytes& data, u32 resource_offset, u32 type) {
    u32 name_offset;
    const char* extension;

    if (!internal_name_info(type, name_offset, extension)) {
        return {};
    }

    const u64 start = static_cast<u64>(resource_offset) + name_offset;

    if (start + kResourceNameSize > data.size()) {
        return {};
    }

    std::string name;
    name.reserve(kResourceNameSize);

    for (u32 i = 0; i < kResourceNameSize; ++i) {
        const unsigned char character = data[static_cast<size_t>(start) + i];

        if (character == 0) {
            break;
        }
        if (character < 0x20 || character > 0x7E) {
            return {};
        }

        name.push_back(static_cast<char>(character));
    }

    if (name.empty()) {
        return {};
    }

    if (type == 0) { // for some reason only SPMs have extensions in their header
        return name;
    } else {
        return name + extension;
    }
}

std::string make_unique_resource_filename(const std::string& requested,
                                          std::set<std::string>& used_names) {
    if (reserve_filename(requested, used_names)) {
        return requested;
    }

    for (u64 copy = 1;; copy++) {
        char suffix[32];
        snprintf(suffix, sizeof(suffix), ".%05llu", static_cast<unsigned long long>(copy));
        std::string candidate = requested + suffix;
        if (reserve_filename(candidate, used_names)) {
            return candidate;
        }
    }
}

bool parse_resource_section_table(const Bytes& data, std::vector<ResourceEntry>& table) {
    table.clear();

    if (data.size() < 0x20) {
        return false;
    }

    const u32 table_offset = read_u32(data, 0x0C);
    const u32 table_size = read_u32(data, 0x10);
    const u32 data_offset = read_u32(data, 0x14);
    const u64 raw_table_end = static_cast<u64>(table_offset) + table_size;
    if (table_size % kResourceEntrySize != 0 || raw_table_end > data.size() ||
        data_offset > data.size() || raw_table_end > data_offset ||
        table_size / kResourceEntrySize > 0x10000) {
        return false;
    }
    const u32 resource_count = table_size / kResourceEntrySize;
    const u64 table_end =
        static_cast<u64>(table_offset) + static_cast<u64>(resource_count) * kResourceEntrySize;
    if (table_end > data.size()) {
        return false;
    }

    table.resize(resource_count);

    std::vector<ResourceEntry*> stored_resources;
    std::set<std::string> used_filenames;

    for (u32 index = 0; index < resource_count; ++index) {
        const u64 entry_offset =
            static_cast<u64>(table_offset) + static_cast<u64>(index) * kResourceEntrySize;

        ResourceEntry& resource = table[index];
        resource.index = index;
        resource.adrs = read_u32(data, entry_offset + 0x00);
        resource.handle = read_u32(data, entry_offset + 0x04);
        resource.ftype = read_u32(data, entry_offset + 0x08);
        resource.common = read_i32(data, entry_offset + 0x0C);

        if (resource.adrs == 0 || resource.common >= 0) {
            continue;
        }
        if (resource.adrs < data_offset || resource.adrs >= data.size()) {
            return false;
        }

        std::string filename = read_internal_resource_name(data, resource.adrs, resource.ftype);

        if (filename.empty()) {
            filename = numbered_resource_filename(index, resource.ftype, &data, resource.adrs);
        }

        resource.filename = make_unique_resource_filename(filename, used_filenames);

        stored_resources.push_back(&resource);
    }

    std::vector<u32> offsets;
    offsets.reserve(stored_resources.size());
    for (const ResourceEntry* resource : stored_resources) {
        offsets.push_back(resource->adrs);
    }
    std::sort(offsets.begin(), offsets.end());
    offsets.erase(std::unique(offsets.begin(), offsets.end()), offsets.end());

    for (ResourceEntry* resource : stored_resources) {
        const auto next = std::upper_bound(offsets.begin(), offsets.end(), resource->adrs);
        const u32 end = next == offsets.end() ? static_cast<u32>(data.size()) : *next;
        resource->slot_size = end - resource->adrs;
    }

    return true;
}

bool parse_resource_section(const Bytes& data, std::vector<ResourceEntry>& resources) {
    std::vector<ResourceEntry> table;

    if (!parse_resource_section_table(data, table)) {
        return false;
    }

    resources.clear();

    for (ResourceEntry& resource : table) {
        if (resource.adrs != 0) {
            resources.push_back(std::move(resource));
        }
    }

    std::sort(resources.begin(), resources.end(),
              [](const ResourceEntry& left, const ResourceEntry& right) {
                  return left.adrs < right.adrs;
              });

    return true;
}

Bytes rebuild_resource_section(const fs::path& input_dir, const ConfigSection& section) {
    Bytes user_data(section.usrDsize, 0);

    if (section.type == format::OD_FADE) {
        if (user_data.size() < sizeof(format::SD_FADE)) {
            throw std::runtime_error("OD_FADE usrD buffer is too small");
        }

        user_data[0] = section.fade_r;
        user_data[1] = section.fade_g;
        user_data[2] = section.fade_b;
        user_data[3] = 0;

        write_i32(user_data, 0x04, static_cast<s32>(section.fade_subs.size()));
        write_u32(user_data, 0x08, 0);

        for (size_t i = 0; i < section.fade_subs.size(); ++i) {
            const u64 entry =
                sizeof(format::SD_FADE) + static_cast<u64>(i) * sizeof(format::SD_FADE_SUB);

            write_i32(user_data, entry + 0x00, section.fade_subs[i].frame);
            write_i32(user_data, entry + 0x04, section.fade_subs[i].alpha);
        }
    }

    for (const auto& [offset, value] : section.usrD_words) {
        write_u32(user_data, offset, value);
    }

    for (const auto& scene : section.scenes) {
        const u64 entry = static_cast<u64>(scene.index) * 0x20;

        write_u32(user_data, entry + 0x00, scene.type);
        write_u32(user_data, entry + 0x04, scene.start);
        write_i32(user_data, entry + 0x08, scene.adr1num);
        write_i32(user_data, entry + 0x0C, scene.adr2num);
        write_u32(user_data, entry + 0x10, scene.top);
        write_u32(user_data, entry + 0x14, scene.end);
        write_u32(user_data, entry + 0x18, scene.pad1);
        write_u32(user_data, entry + 0x1C, scene.pad2);
    }

    const u32 user_data_offset = section.usrDsize == 0 ? 0 : 0x20;

    const bool no_resources =
        section.resources.empty() &&
        (section.type == format::OD_FADE || section.type == format::OD_DISPIN ||
         section.type == format::OD_VRAMCLR || section.type == format::OD_END);

    if (no_resources) {
        Bytes rebuilt(static_cast<size_t>(align_up(0x20ull + section.usrDsize, 0x10)), 0);

        write_u16(rebuilt, 0x00, section.type);
        write_u16(rebuilt, 0x02, section.first);
        write_u32(rebuilt, 0x04, user_data_offset);
        write_u32(rebuilt, 0x08, section.usrDsize);
        write_u32(rebuilt, 0x0C, 0);
        write_u32(rebuilt, 0x10, 0);
        write_u32(rebuilt, 0x14, 0);
        write_u32(rebuilt, 0x18, 0);
        write_u32(rebuilt, 0x1C, section.Dcnt);

        if (!user_data.empty()) {
            memcpy(rebuilt.data() + user_data_offset, user_data.data(), user_data.size());
        }

        return rebuilt;
    }

    const u32 table_offset = static_cast<u32>(align_up(0x20ull + section.usrDsize, 0x10));

    const u32 table_size =
        static_cast<u32>(static_cast<u64>(section.resources.size()) * sizeof(format::ADRD));

    const u32 data_offset =
        static_cast<u32>(align_up(static_cast<u64>(table_offset) + table_size, 0x10));

    Bytes rebuilt(data_offset, 0);

    write_u16(rebuilt, 0x00, section.type);
    write_u16(rebuilt, 0x02, section.first);
    write_u32(rebuilt, 0x04, user_data_offset);
    write_u32(rebuilt, 0x08, section.usrDsize);
    write_u32(rebuilt, 0x0C, table_offset);
    write_u32(rebuilt, 0x10, table_size);
    write_u32(rebuilt, 0x14, data_offset);
    write_u32(rebuilt, 0x18, 0);
    write_u32(rebuilt, 0x1C, section.Dcnt);

    if (!user_data.empty()) {
        memcpy(rebuilt.data() + user_data_offset, user_data.data(), user_data.size());
    }

    std::vector<const ConfigResource*> resources_by_index(section.resources.size(), nullptr);
    std::vector<const ConfigResource*> local_resources;

    for (const ConfigResource& resource : section.resources) {
        if (resource.index >= resources_by_index.size() ||
            resources_by_index[resource.index] != nullptr) {
            throw std::runtime_error("section '" + section.name +
                                     "' has duplicate or sparse resource indices");
        }
        resources_by_index[resource.index] = &resource;

        if (resource.data_order >= 0) {
            local_resources.push_back(&resource);
        }
    }

    std::sort(local_resources.begin(), local_resources.end(),
              [](const ConfigResource* left, const ConfigResource* right) {
                  return left->data_order < right->data_order;
              });

    for (u32 index = 0; index < resources_by_index.size(); ++index) {
        if (resources_by_index[index] == nullptr) {
            throw std::runtime_error("section '" + section.name +
                                     "' has duplicate or sparse resource indices");
        }
        const ConfigResource& resource = *resources_by_index[index];
        const u64 entry =
            static_cast<u64>(table_offset) + static_cast<u64>(index) * kResourceEntrySize;

        write_u32(rebuilt, entry + 0x00, 0);
        write_u32(rebuilt, entry + 0x04, resource.handle);
        write_u32(rebuilt, entry + 0x08, resource.ftype);
        write_i32(rebuilt, entry + 0x0C, resource.common);
    }

    for (const ConfigResource* resource : local_resources) {
        rebuilt.resize(static_cast<size_t>(align_up(rebuilt.size(), 0x10)), 0);

        const u32 resource_offset = static_cast<u32>(rebuilt.size());

        const u64 table_entry =
            static_cast<u64>(table_offset) + static_cast<u64>(resource->index) * kResourceEntrySize;

        write_u32(rebuilt, table_entry + 0x00, resource_offset);

        const Bytes file_data = read_file(input_dir / fs::path(resource->path));

        rebuilt.insert(rebuilt.end(), file_data.begin(), file_data.end());
    }

    const u64 data_size = rebuilt.size() - data_offset;
    const u32 aligned_data_size = checked_u32(align_up(data_size, 0x10), "P3STR_SD dataDsize");
    write_u32(rebuilt, 0x18, aligned_data_size);
    rebuilt.resize(checked_size(static_cast<u64>(data_offset) + data_size,
                                "P3STR_SD resource section"),
                   0);

    return rebuilt;
}

} // namespace ptr2::detail
