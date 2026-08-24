#include "xtr_names.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <type_traits>

namespace ptr2::detail {
namespace {

template <typename T, size_t N>
std::string named_value(T value, const std::array<std::pair<const char*, T>, N>& names) {
    for (const auto& item : names) {
        if (value == item.second) {
            return item.first;
        }
    }

    if constexpr (std::is_signed_v<T>) {
        return std::to_string(value);
    } else {
        return hex_value(value);
    }
}

std::string od_type_name(u16 value) {
    for (const auto& item : kOdTypeNames) {
        if (value == static_cast<u16>(item.second)) {
            return item.first;
        }
    }
    return hex_value(value);
}

const char* section_base_name(u16 type) {
    switch (type) {
    case format::OD_COMMON:
        return "common";
    case format::OD_VRAM:
        return "vram";
    case format::OD_SCENE:
        return "scene";
    case format::OD_DISPIN:
        return "dispin";
    case format::OD_VRAMCLR:
        return "vram_clear";
    case format::OD_FADE:
        return "fade";
    case format::OD_END:
        return "end";
    default:
        return "data";
    }
}

bool section_read_pos_less(const SectionInfo* left, const SectionInfo* right) {
    return left->read_pos < right->read_pos;
}

bool section_stream_order_less(const LogicalSection* left, const LogicalSection* right) {
    if (left->streamed != right->streamed) {
        return !left->streamed;
    }
    return left->stream_packet < right->stream_packet;
}

void set_section_name(LogicalSection& section, std::map<std::string, u32>& counters) {
    const char* base = section_base_name(read_u16(section.unpacked, 0x00));
    u32 number = counters[base]++;

    char name[64];
    snprintf(name, sizeof(name), "%s_%02u", base, number);
    section.name = name;
}

std::string resource_path(const LogicalSection& section, const ResourceEntry& resource) {
    if ((resource.adrs == 0) || (resource.common >= 0) || resource.filename.empty()) {
        return "-";
    }
    return section.directory + "/files/" + resource.filename;
}

std::string common_resource_path(const LogicalSection* common_section, s32 common_index) {
    if ((common_section == nullptr) || (common_index < 0) ||
        (static_cast<size_t>(common_index) >= common_section->resources.size())) {
        return std::string();
    }

    return resource_path(*common_section,
                         common_section->resources[static_cast<size_t>(common_index)]);
}

std::string scene_reference_path(const LogicalSection& section,
                                 const LogicalSection* common_section, s32 adrd_index) {
    if ((adrd_index < 0) || (static_cast<size_t>(adrd_index) >= section.resources.size())) {
        return std::string();
    }

    const ResourceEntry& resource = section.resources[static_cast<size_t>(adrd_index)];
    if (resource.common >= 0) {
        return common_resource_path(common_section, resource.common);
    }

    std::string path = resource_path(section, resource);
    return (path == "-") ? std::string() : path;
}

void print_config_string(FILE* fp, const std::string& text) {
    fputc('"', fp);
    for (char c : text) {
        if ((c == '"') || (c == '\\')) {
            fputc('\\', fp);
        }
        fputc(c, fp);
    }
    fputc('"', fp);
}

void print_scene_raw(FILE* fp, const char* field, s32 value) {
    fprintf(fp, "    %s: %d,\n", field, value);
}

void print_scene_ref(FILE* fp, const LogicalSection& section, const LogicalSection* common_section,
                     const char* role, const char* raw_field, s32 value) {
    std::string path = scene_reference_path(section, common_section, value);
    if (path.empty()) {
        print_scene_raw(fp, raw_field, value);
        return;
    }

    fprintf(fp, "    %s: ", role);
    print_config_string(fp, path);
    fprintf(fp, ",\n");
}

void write_scene_section(FILE* fp, const LogicalSection& section,
                         const LogicalSection* common_section) {
    u32 usr_d = read_u32(section.unpacked, 0x04);
    u32 count = read_u32(section.unpacked, 0x1C);

    fprintf(fp, "\nSCENE_SECTION { name: %s }\n", section.name.c_str());

    for (u32 i = 0; i < count; i++) {
        u64 entry = usr_d + (static_cast<u64>(i) * sizeof(format::SD_SCENE));
        u32 type = read_u32(section.unpacked, entry + 0x00);
        s32 adr1num = read_i32(section.unpacked, entry + 0x08);
        s32 adr2num = read_i32(section.unpacked, entry + 0x0C);
        u32 pad1 = read_u32(section.unpacked, entry + 0x18);
        u32 pad2 = read_u32(section.unpacked, entry + 0x1C);

        std::string type_name = named_value(type, kSceneTypeNames);
        fprintf(fp, "SD_SCENE {\n");
        fprintf(fp, "    type: %s,\n", type_name.c_str());
        fprintf(fp, "    start: %u,\n", read_u32(section.unpacked, entry + 0x04));
        fprintf(fp, "    top: %u,\n", read_u32(section.unpacked, entry + 0x10));
        fprintf(fp, "    end: %u,\n", read_u32(section.unpacked, entry + 0x14));

        switch (type) {
        case format::STE_MDL:
            print_scene_ref(fp, section, common_section, "model", "adr1num", adr1num);
            if (adr2num != 0)
                print_scene_raw(fp, "adr2num", adr2num);
            break;
        case format::STE_ANI:
            print_scene_ref(fp, section, common_section, "model", "adr1num", adr1num);
            print_scene_ref(fp, section, common_section, "animation", "adr2num", adr2num);
            break;
        case format::STE_ANIPOS:
            print_scene_ref(fp, section, common_section, "model", "adr1num", adr1num);
            print_scene_ref(fp, section, common_section, "position_animation", "adr2num", adr2num);
            break;
        case format::STE_CAM:
            print_scene_ref(fp, section, common_section, "camera", "adr1num", adr1num);
            if (adr2num != 0)
                print_scene_raw(fp, "adr2num", adr2num);
            break;
        case format::STE_TM2:
            print_scene_ref(fp, section, common_section, "texture", "adr1num", adr1num);
            if (adr2num != 0)
                print_scene_raw(fp, "adr2num", adr2num);
            break;
        case format::STE_CL2:
            print_scene_ref(fp, section, common_section, "cl2_a", "adr1num", adr1num);
            print_scene_ref(fp, section, common_section, "cl2_b", "adr2num", adr2num);
            break;
        default:
            print_scene_raw(fp, "adr1num", adr1num);
            print_scene_raw(fp, "adr2num", adr2num);
            break;
        }

        if (pad1 != 0) {
            fprintf(fp, "    pad1: %s,\n", hex_value(pad1).c_str());
        }
        if (pad2 != 0) {
            fprintf(fp, "    pad2: %s,\n", hex_value(pad2).c_str());
        }
        fprintf(fp, "}\n");
    }
}

const SectionInfo* find_trbox(const ParsedXtr& parsed, u32 index) {
    for (const SectionInfo& section : parsed.sections) {
        if (section.index == index) {
            return &section;
        }
    }
    return nullptr;
}

} // namespace

std::vector<LogicalSection> collect_logical_sections(const ParsedXtr& parsed) {
    std::vector<LogicalSection> result;
    std::map<std::string, u32> counters;

    std::vector<const SectionInfo*> initial;
    for (const SectionInfo& section : parsed.sections) {
        initial.push_back(&section);
    }
    std::sort(initial.begin(), initial.end(), section_read_pos_less);

    for (const SectionInfo* section : initial) {
        LogicalSection logical;
        logical.streamed = false;
        logical.trbox_index = section->index;
        logical.trpos = section->trpos;
        logical.unpacked = section->unpacked;

        char directory[64];
        snprintf(directory, sizeof(directory), "sections/%02u", section->index);
        logical.directory = directory;

        if (!parse_resource_section_table(logical.unpacked, logical.resources)) {
            throw std::runtime_error("TRBOX_TR " + std::to_string(section->index) +
                                     " does not contain P3STR_SD/ADRD data");
        }

        set_section_name(logical, counters);
        result.push_back(std::move(logical));
    }

    std::vector<StreamedSectionInfo> streamed =
        parse_streamed_sections(parsed.tail, parsed.channel);

    for (size_t i = 0; i < streamed.size(); i++) {
        LogicalSection logical;
        logical.streamed = true;
        logical.stream_frame = streamed[i].frame;
        logical.stream_lane = streamed[i].lane;
        logical.stream_packet = streamed[i].start_packet;
        logical.trpos = streamed[i].trpos;
        logical.unpacked = streamed[i].unpacked;

        char directory[64];
        snprintf(directory, sizeof(directory), "sections/stream_%02zu", i);
        logical.directory = directory;

        if (!parse_resource_section_table(logical.unpacked, logical.resources)) {
            throw std::runtime_error("streamed P3STR_SD " + std::to_string(i) +
                                     " does not contain ADRD data");
        }

        set_section_name(logical, counters);
        result.push_back(std::move(logical));
    }

    return result;
}

void write_config(const fs::path& path, const ParsedXtr& parsed) {
    using FileHandle = std::unique_ptr<FILE, decltype(&fclose)>;
    FileHandle file(fopen(path.string().c_str(), "w"), &fclose);
    if (!file) {
        throw std::runtime_error("write_config: failed to create \"" + path.string() + "\"");
    }
    FILE* output = file.get();

    std::vector<LogicalSection> sections = collect_logical_sections(parsed);

    std::map<u32, std::vector<const LogicalSection*>> by_address;
    for (const LogicalSection& section : sections) {
        by_address[section.trpos].push_back(&section);
    }
    for (auto& item : by_address) {
        std::stable_sort(item.second.begin(), item.second.end(), section_stream_order_less);
    }

    std::map<u32, size_t> next_at_address;
    std::vector<const LogicalSection*> od_sections(parsed.ODcnt, nullptr);

    for (u32 i = 0; i < parsed.ODcnt; i++) {
        u64 entry = 0x110 + (static_cast<u64>(i) * 0x20);
        u32 adr = read_u32(parsed.header, entry + 0x1C);
        if (adr == 0) {
            continue;
        }

        auto found = by_address.find(adr);
        if ((found == by_address.end()) || found->second.empty()) {
            continue;
        }

        size_t& next = next_at_address[adr];
        if (next < found->second.size()) {
            od_sections[i] = found->second[next++];
        } else {
            od_sections[i] = found->second.back();
        }
    }

    const LogicalSection* common_section = nullptr;
    for (u32 i = 0; i < parsed.ODcnt; i++) {
        u64 entry = 0x110 + (static_cast<u64>(i) * 0x20);
        if (read_i16(parsed.header, entry) != format::OD_COMMON) {
            continue;
        }

        u32 adr = read_u32(parsed.header, entry + 0x1C);
        for (const LogicalSection& section : sections) {
            if ((section.trpos == adr) && (read_u16(section.unpacked, 0x00) == format::OD_COMMON)) {
                common_section = &section;
                if (!section.streamed) {
                    break;
                }
            }
        }
    }

    if (common_section == nullptr) {
        for (const LogicalSection& section : sections) {
            if (read_u16(section.unpacked, 0x00) == format::OD_COMMON) {
                common_section = &section;
            }
        }
    }

    fprintf(output, "PTR2_XTR_TEXT 10\n\n");
    fprintf(output, "P3STR { buf_size: %s }\n\n", hex_value(parsed.buf_size).c_str());
    fprintf(output, "TIMELINE_BEGIN\n");

    std::set<std::string> emitted_scenes;
    for (u32 i = 0; i < parsed.ODcnt; i++) {
        u64 entry = 0x110 + (static_cast<u64>(i) * 0x20);
        s16 od_type = read_i16(parsed.header, entry + 0x00);
        s16 first = read_i16(parsed.header, entry + 0x02);
        u32 pad1 = read_u32(parsed.header, entry + 0x14);
        u32 pad2 = read_u32(parsed.header, entry + 0x18);
        u32 adr = read_u32(parsed.header, entry + 0x1C);
        const LogicalSection* data_section = od_sections[i];

        std::string od_name = named_value(od_type, kOdTypeNames);
        std::string use_name = named_value(read_i16(parsed.header, entry + 0x0C), kDnumNames);
        std::string draw_name = named_value(read_i16(parsed.header, entry + 0x0E), kDnumNames);

        fprintf(output, "\nP3SRT_OD { od_type: %s", od_name.c_str());
        if (first != 0)
            fprintf(output, ", first: %d", first);
        fprintf(output, ", start: %u", read_u32(parsed.header, entry + 0x04));
        fprintf(output, ", end: %u", read_u32(parsed.header, entry + 0x08));
        fprintf(output, ", use: %s", use_name.c_str());
        fprintf(output, ", draw: %s", draw_name.c_str());
        fprintf(output, ", pri: %s", hex_value(read_u32(parsed.header, entry + 0x10)).c_str());

        if (od_type == format::OD_VRAMCLR) {
            fprintf(output, ", r: %u, g: %u, b: %u, a: %u", pad1 & 0xFF, (pad1 >> 8) & 0xFF,
                    (pad1 >> 16) & 0xFF, (pad1 >> 24) & 0xFF);
        } else if (pad1 != 0) {
            fprintf(output, ", pad1: %s", hex_value(pad1).c_str());
        }

        if (pad2 != 0) {
            fprintf(output, ", pad2: %s", hex_value(pad2).c_str());
        }

        if (data_section != nullptr) {
            fprintf(output, ", data: %s", data_section->name.c_str());
        } else if (adr != 0) {
            fprintf(output, ", adr: %s", hex_value(adr).c_str());
        } else {
            fprintf(output, ", data: none");
        }
        fprintf(output, " }\n");

        if ((data_section != nullptr) && (od_type == format::OD_SCENE) &&
            emitted_scenes.insert(data_section->name).second) {
            write_scene_section(output, *data_section, common_section);
        }
    }

    for (const LogicalSection& section : sections) {
        if ((read_u16(section.unpacked, 0x00) == format::OD_SCENE) &&
            emitted_scenes.insert(section.name).second) {
            write_scene_section(output, section, common_section);
        }
    }

    fprintf(output, "\nTIMELINE_END\n\n");
    fprintf(output, "SUPPORT_BEGIN\n");

    for (const LogicalSection& section : sections) {
        u16 type = read_u16(section.unpacked, 0x00);
        u16 first = read_u16(section.unpacked, 0x02);
        u32 usr_d = read_u32(section.unpacked, 0x04);
        u32 usr_d_size = read_u32(section.unpacked, 0x08);

        if (section.streamed) {
            fprintf(output, "\nSTREAM_SECTION { name: %s, trpos: %s, frame: %llu, lane: %u }\n",
                    section.name.c_str(), hex_value(section.trpos).c_str(),
                    static_cast<unsigned long long>(section.stream_frame), section.stream_lane);
        } else {
            fprintf(output, "\nTRBOX_TR { name: %s, trpos: %s", section.name.c_str(),
                    hex_value(section.trpos).c_str());

            const SectionInfo* trbox = find_trbox(parsed, section.trbox_index);
            if ((trbox != nullptr) && (trbox->pad != 0)) {
                fprintf(output, ", pad: %s", hex_value(trbox->pad).c_str());
            }
            fprintf(output, " }\n");
        }

        std::string type_name = od_type_name(type);
        fprintf(output, "P3STR_SD { type: %s", type_name.c_str());
        if (first != 0)
            fprintf(output, ", first: %u", first);
        fprintf(output, " }\n");

        if (type == format::OD_VRAM) {
            u32 count = read_u32(section.unpacked, 0x1C);
            for (u32 index = 0; index < count; index++) {
                u32 value = read_u32(section.unpacked, usr_d + (static_cast<u64>(index) * 4));
                if (value == 0) {
                    continue;
                }

                std::string texture;
                if (index < section.resources.size()) {
                    texture = resource_path(section, section.resources[index]);
                }

                if (!texture.empty() && (texture != "-")) {
                    fprintf(output, "VRAM_USR { texture: ");
                    print_config_string(output, texture);
                    fprintf(output, ", selector: %s }\n", hex_value(value).c_str());
                } else {
                    fprintf(output, "usrD_word { byte_offset: %s, value: %s }\n",
                            hex_value(index * 4ull).c_str(), hex_value(value).c_str());
                }
            }

            for (u32 offset = count * 4; offset + 4 <= usr_d_size; offset += 4) {
                u32 value = read_u32(section.unpacked, usr_d + offset);
                if (value != 0) {
                    fprintf(output, "usrD_word { byte_offset: %s, value: %s }\n",
                            hex_value(offset).c_str(), hex_value(value).c_str());
                }
            }
        } else if (type == format::OD_FADE) {
            s32 count = read_i32(section.unpacked, usr_d + 0x04);

            fprintf(output, "SD_FADE { r: %u, g: %u, b: %u }\n", section.unpacked[usr_d + 0],
                    section.unpacked[usr_d + 1], section.unpacked[usr_d + 2]);

            for (s32 i = 0; i < count; i++) {
                u64 entry = usr_d + sizeof(format::SD_FADE) +
                            (static_cast<u64>(i) * sizeof(format::SD_FADE_SUB));
                fprintf(output, "SD_FADE_SUB { frame: %d, alpha: %d }\n",
                        read_i32(section.unpacked, entry), read_i32(section.unpacked, entry + 4));
            }
        } else if (type != format::OD_SCENE) {
            for (u32 offset = 0; offset + 4 <= usr_d_size; offset += 4) {
                u32 value = read_u32(section.unpacked, usr_d + offset);
                if (value != 0) {
                    fprintf(output, "usrD_word { byte_offset: %s, value: %s }\n",
                            hex_value(offset).c_str(), hex_value(value).c_str());
                }
            }
        }

        for (const ResourceEntry& resource : section.resources) {
            std::string ftype_name = named_value(resource.ftype, kAdrdFtypeNames);
            fprintf(output, "ADRD { ftype: %s", ftype_name.c_str());

            if (resource.handle != 0) {
                fprintf(output, ", handle: %s", hex_value(resource.handle).c_str());
            }

            if (resource.common >= 0) {
                std::string resolved = common_resource_path(common_section, resource.common);
                if (resolved.empty() || (resolved == "-")) {
                    fprintf(output, ", common_index: %d", resource.common);
                } else {
                    fprintf(output, ", common: ");
                    print_config_string(output, resolved);
                }
            } else {
                fprintf(output, ", path: ");
                print_config_string(output, resource_path(section, resource));
            }
            fprintf(output, " }\n");
        }
    }

    fprintf(output, "\nSUPPORT_END\n");
    if (ferror(output) != 0) {
        throw std::runtime_error("write_config: failed to write \"" + path.string() + "\"");
    }
}

} // namespace ptr2::detail
