#include "xtr_names.hpp"
#include "xtr_syntax.hpp"
#include "xtr_types.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <limits>
#include <map>
#include <set>
#include <type_traits>
#include <utility>

namespace ptr2::detail {

u64 parse_integer(const std::string& token, const std::string& context) {
    try {
        size_t used = 0;
        const u64 value = std::stoull(token, &used, 0);
        if (used != token.size() || (!token.empty() && token.front() == '-')) {
            throw std::invalid_argument("trailing input");
        }
        return value;
    } catch (const std::exception&) {
        throw std::runtime_error("Invalid integer for " + context + ": " + token);
    }
}

s64 parse_signed_integer(const std::string& token, const std::string& context) {
    try {
        size_t used = 0;
        if (!token.empty() && token.front() == '-') {
            const s64 value = std::stoll(token, &used, 0);
            if (used != token.size()) {
                throw std::invalid_argument("trailing input");
            }
            return value;
        }
        const u64 value = std::stoull(token, &used, 0);
        if (used != token.size() || value > std::numeric_limits<u32>::max()) {
            throw std::invalid_argument("out of range");
        }
        return static_cast<s32>(static_cast<u32>(value));
    } catch (const std::exception&) {
        throw std::runtime_error("Invalid integer for " + context + ": " + token);
    }
}

template <typename T, size_t N>
T parse_named_value(const std::string& token, const std::array<std::pair<const char*, T>, N>& names,
                    const std::string& context) {
    for (const auto& item : names) {
        if (token == item.first) {
            return item.second;
        }
    }
    if constexpr (std::is_signed_v<T>) {
        const s64 value = parse_signed_integer(token, context);
        if (value < std::numeric_limits<T>::min() || value > std::numeric_limits<T>::max()) {
            throw std::runtime_error(context + " is out of range: " + token);
        }
        return static_cast<T>(value);
    } else {
        const u64 value = parse_integer(token, context);
        if (value > std::numeric_limits<T>::max()) {
            throw std::runtime_error(context + " is out of range: " + token);
        }
        return static_cast<T>(value);
    }
}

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

using NamedFields = std::map<std::string, std::string>;

NamedFields collect_named_fields(const ConfigTextRecord& record, const fs::path& path) {
    if (!record.has_fields) {
        throw std::runtime_error("Expected '{' after " + record.name + " at " + path.string() +
                                 ":" + std::to_string(record.line));
    }
    NamedFields fields;
    for (const auto& field : record.fields) {
        if (!fields.emplace(field.name, field.value).second) {
            throw std::runtime_error("Duplicate field '" + field.name + "' in " + record.name +
                                     " at " + path.string() + ":" + std::to_string(field.line));
        }
    }
    return fields;
}

const std::string& require_field(const NamedFields& fields, const char* name, const fs::path& path,
                                 size_t line_number, const char* record_name) {
    const auto it = fields.find(name);
    if (it == fields.end()) {
        throw std::runtime_error("Missing field '" + std::string(name) + "' in " + record_name +
                                 " at " + path.string() + ":" + std::to_string(line_number));
    }
    return it->second;
}

void require_only_fields(const NamedFields& fields, std::initializer_list<const char*> allowed,
                         const fs::path& path, size_t line_number, const char* record_name) {
    std::set<std::string> allowed_names;
    for (const char* name : allowed) {
        allowed_names.emplace(name);
    }
    for (const auto& [name, value] : fields) {
        (void)value;
        if (allowed_names.count(name) == 0) {
            throw std::runtime_error("Unknown field '" + name + "' in " + record_name + " at " +
                                     path.string() + ":" + std::to_string(line_number));
        }
    }
}

u32 field_u32(const NamedFields& fields, const char* name, const fs::path& path, size_t line_number,
              const char* record_name) {
    const std::string& value = require_field(fields, name, path, line_number, record_name);
    return checked_u32(parse_integer(value, std::string(record_name) + "::" + name), name);
}

s32 field_i32(const NamedFields& fields, const char* name, const fs::path& path, size_t line_number,
              const char* record_name) {
    const std::string& token = require_field(fields, name, path, line_number, record_name);
    const s64 value = parse_signed_integer(token, std::string(record_name) + "::" + name);
    const std::string context = std::string(record_name) + "::" + name;
    if (value < std::numeric_limits<s32>::min() || value > std::numeric_limits<s32>::max()) {
        throw std::runtime_error(context + " is out of range: " + token);
    }
    return static_cast<s32>(value);
}

u16 field_u16(const NamedFields& fields, const char* name, const fs::path& path, size_t line_number,
              const char* record_name) {
    const u32 value = field_u32(fields, name, path, line_number, record_name);
    if (value > std::numeric_limits<u16>::max()) {
        throw std::runtime_error(std::string(record_name) + "::" + name + " is out of range");
    }
    return static_cast<u16>(value);
}

s16 field_i16(const NamedFields& fields, const char* name, const fs::path& path, size_t line_number,
              const char* record_name) {
    const s32 value = field_i32(fields, name, path, line_number, record_name);
    if (value < std::numeric_limits<s16>::min() || value > std::numeric_limits<s16>::max()) {
        throw std::runtime_error(std::string(record_name) + "::" + name + " is out of range");
    }
    return static_cast<s16>(value);
}

u8 field_u8(const NamedFields& fields, const char* name, const fs::path& path, size_t line_number,
            const char* record_name) {
    const u32 value = field_u32(fields, name, path, line_number, record_name);
    if (value > std::numeric_limits<u8>::max()) {
        throw std::runtime_error(std::string(record_name) + "::" + name + " is out of range");
    }
    return static_cast<u8>(value);
}

XtrConfig read_config(const fs::path& path) {
    const ConfigTextDocument document = parse_config_text(path);
    const u64 version = parse_integer(document.version, "version");
    if (version != 10) {
        throw std::runtime_error("Unsupported config version: " + std::to_string(version));
    }
    XtrConfig config;
    size_t current_section = std::numeric_limits<size_t>::max();
    bool has_current_scene_section = false;
    std::string current_scene_data_ref;
    std::map<std::string, std::vector<ConfigSdScene>> pending_scene_lists;

    auto require_current_section = [&](const char* record_name,
                                       size_t record_line) -> ConfigSection& {
        if (current_section >= config.sections.size()) {
            throw std::runtime_error(std::string(record_name) +
                                     " must appear after a TRBOX_TR or STREAM_SECTION record at " +
                                     path.string() + ":" + std::to_string(record_line));
        }
        return config.sections[current_section];
    };

    auto parse_scene = [&](const NamedFields& fields, size_t record_line) {
        static const std::set<std::string> base_fields = {"type", "start", "top", "end"};
        static const std::set<std::string> optional_fields = {
            "adr1num", "adr2num", "pad1",  "pad2", "model", "animation", "position_animation",
            "camera",  "texture", "cl2_a", "cl2_b"};
        for (const auto& [name, value] : fields) {
            (void)value;
            if (base_fields.count(name) == 0 && optional_fields.count(name) == 0) {
                throw std::runtime_error("Unknown field '" + name + "' in SD_SCENE at " +
                                         path.string() + ":" + std::to_string(record_line));
            }
        }

        if (!has_current_scene_section) {
            throw std::runtime_error("SD_SCENE must appear after SCENE_SECTION at " +
                                     path.string() + ":" + std::to_string(record_line));
        }
        auto& scene_list = pending_scene_lists.at(current_scene_data_ref);

        ConfigSdScene scene;
        scene.index = static_cast<u32>(scene_list.size());
        scene.type =
            parse_named_value<u32>(require_field(fields, "type", path, record_line, "SD_SCENE"),
                                   kSceneTypeNames, "SD_SCENE::type");
        scene.start = field_u32(fields, "start", path, record_line, "SD_SCENE");
        scene.top = field_u32(fields, "top", path, record_line, "SD_SCENE");
        scene.end = field_u32(fields, "end", path, record_line, "SD_SCENE");
        if (fields.count("pad1") != 0) {
            scene.pad1 = field_u32(fields, "pad1", path, record_line, "SD_SCENE");
        }
        if (fields.count("pad2") != 0) {
            scene.pad2 = field_u32(fields, "pad2", path, record_line, "SD_SCENE");
        }

        if (fields.count("adr1num") != 0) {
            scene.adr1num = field_i32(fields, "adr1num", path, record_line, "SD_SCENE");
            scene.raw_adr1 = true;
        }
        if (fields.count("adr2num") != 0) {
            scene.adr2num = field_i32(fields, "adr2num", path, record_line, "SD_SCENE");
            scene.raw_adr2 = true;
        }
        for (const char* role :
             {"model", "animation", "position_animation", "camera", "texture", "cl2_a", "cl2_b"}) {
            const auto it = fields.find(role);
            if (it != fields.end()) {
                scene.references.emplace(role, it->second);
            }
        }
        scene_list.push_back(std::move(scene));
    };

    for (const ConfigTextRecord& record : document.records) {
        const std::string& command = record.name;
        const size_t line_number = record.line;
        if (command == "TIMELINE_BEGIN" || command == "TIMELINE_END" ||
            command == "SUPPORT_BEGIN" || command == "SUPPORT_END") {
            if (record.has_fields) {
                throw std::runtime_error(command + " does not take fields at " + path.string() +
                                         ":" + std::to_string(line_number));
            }
            if (command == "TIMELINE_END" || command == "SUPPORT_BEGIN") {
                has_current_scene_section = false;
            }
            continue;
        }

        if (command == "SCENE_SECTION") {
            const NamedFields fields = collect_named_fields(record, path);
            require_only_fields(fields, {"name"}, path, line_number, "SCENE_SECTION");
            current_scene_data_ref =
                require_field(fields, "name", path, line_number, "SCENE_SECTION");
            has_current_scene_section = true;
            if (pending_scene_lists.count(current_scene_data_ref) != 0) {
                throw std::runtime_error("Duplicate SCENE_SECTION for data reference '" +
                                         current_scene_data_ref + "'");
            }
            pending_scene_lists.emplace(current_scene_data_ref, std::vector<ConfigSdScene>{});
            continue;
        }

        if (command == "SD_SCENE") {
            parse_scene(collect_named_fields(record, path), line_number);
            continue;
        }

        const NamedFields fields = collect_named_fields(record, path);
        if (command == "P3STR") {
            require_only_fields(fields, {"buf_size"}, path, line_number, "P3STR");
            config.buf_size = field_u32(fields, "buf_size", path, line_number, "P3STR");
        } else if (command == "P3SRT_OD") {
            require_only_fields(fields,
                                {"od_type", "first", "start", "end", "use", "draw", "pri", "data",
                                 "adr", "pad1", "pad2", "r", "g", "b", "a"},
                                path, line_number, "P3SRT_OD");
            ConfigP3srtOd od;
            od.index = static_cast<u32>(config.p3srt_od.size());
            od.od_type = parse_named_value<s16>(
                require_field(fields, "od_type", path, line_number, "P3SRT_OD"), kOdTypeNames,
                "P3SRT_OD::od_type");
            if (fields.count("first") != 0) {
                od.first = field_i16(fields, "first", path, line_number, "P3SRT_OD");
            }
            od.start = field_u32(fields, "start", path, line_number, "P3SRT_OD");
            od.end = field_u32(fields, "end", path, line_number, "P3SRT_OD");
            od.use =
                parse_named_value<s16>(require_field(fields, "use", path, line_number, "P3SRT_OD"),
                                       kDnumNames, "P3SRT_OD::use");
            od.draw =
                parse_named_value<s16>(require_field(fields, "draw", path, line_number, "P3SRT_OD"),
                                       kDnumNames, "P3SRT_OD::draw");
            od.pri = field_u32(fields, "pri", path, line_number, "P3SRT_OD");
            if (fields.count("pad1") != 0) {
                od.pad1 = field_u32(fields, "pad1", path, line_number, "P3SRT_OD");
            }
            if (fields.count("pad2") != 0) {
                od.pad2 = field_u32(fields, "pad2", path, line_number, "P3SRT_OD");
            }
            const auto data_field = fields.find("data");
            const auto adr_field = fields.find("adr");
            if (data_field != fields.end() && adr_field != fields.end()) {
                throw std::runtime_error("P3SRT_OD cannot define both data and adr at " +
                                         path.string() + ":" + std::to_string(line_number));
            }
            if (data_field != fields.end()) {
                od.data_ref = data_field->second;
            } else if (adr_field != fields.end()) {
                od.adr = field_u32(fields, "adr", path, line_number, "P3SRT_OD");
            } else {
                od.data_ref = "none";
            }
            const bool has_rgba =
                fields.count("r") || fields.count("g") || fields.count("b") || fields.count("a");
            if (od.od_type == format::OD_VRAMCLR && has_rgba) {
                const auto byte_field = [&](const char* name) -> u8 {
                    const auto it = fields.find(name);
                    if (it == fields.end()) {
                        return 0;
                    }
                    return field_u8(fields, name, path, line_number, "P3SRT_OD");
                };
                od.clear_r = byte_field("r");
                od.clear_g = byte_field("g");
                od.clear_b = byte_field("b");
                od.clear_a = byte_field("a");
                od.pad1 =
                    static_cast<u32>(od.clear_r) | // stores the VRAM clear color in the pad1 word.
                    (static_cast<u32>(od.clear_g) << 8) | (static_cast<u32>(od.clear_b) << 16) |
                    (static_cast<u32>(od.clear_a) << 24);
            }
            config.p3srt_od.push_back(od);
        } else if (command == "TRBOX_TR" || command == "STREAM_SECTION") {
            const bool streamed = command == "STREAM_SECTION";
            if (streamed) {
                require_only_fields(fields, {"name", "trpos", "frame", "lane"}, path, line_number,
                                    "STREAM_SECTION");
            } else {
                require_only_fields(fields, {"name", "trpos", "pad"}, path, line_number,
                                    "TRBOX_TR");
                size_t initial_count = 0;
                for (const auto& existing : config.sections) {
                    if (!existing.streamed)
                        ++initial_count;
                }
                if (initial_count >= kTrboxCount) {
                    throw std::runtime_error("Config defines more than 16 TRBOX_TR sections");
                }
            }
            ConfigSection section;
            section.index = static_cast<u32>(config.sections.size());
            section.name = require_field(fields, "name", path, line_number,
                                         streamed ? "STREAM_SECTION" : "TRBOX_TR");
            section.streamed = streamed;
            section.trpos = field_u32(fields, "trpos", path, line_number,
                                      streamed ? "STREAM_SECTION" : "TRBOX_TR");
            if (streamed) {
                section.stream_frame =
                    field_u32(fields, "frame", path, line_number, "STREAM_SECTION");
                section.stream_lane =
                    field_u16(fields, "lane", path, line_number, "STREAM_SECTION");
                if (section.stream_lane > 29) {
                    throw std::runtime_error(
                        "STREAM_SECTION::lane exceeds the 32-channel XTR limit");
                }
            } else {
                if (fields.count("pad") != 0) {
                    section.pad = field_u32(fields, "pad", path, line_number, "TRBOX_TR");
                }
                u32 next_trbox = 0;
                for (const auto& existing : config.sections) {
                    if (!existing.streamed)
                        ++next_trbox;
                }
                section.trbox_index = next_trbox;
            }
            config.sections.push_back(std::move(section));
            current_section = config.sections.size() - 1;
            has_current_scene_section = false;
        } else if (command == "P3STR_SD") {
            require_only_fields(fields, {"type", "first"}, path, line_number, "P3STR_SD");
            auto& section = require_current_section("P3STR_SD", line_number);
            if (section.has_p3str_sd) {
                throw std::runtime_error("Duplicate P3STR_SD for current TRBOX_TR");
            }
            const std::string& type_token =
                require_field(fields, "type", path, line_number, "P3STR_SD");
            bool named_type = false;
            for (const auto& item : kOdTypeNames) {
                if (type_token == item.first) {
                    section.type = static_cast<u16>(item.second);
                    named_type = true;
                    break;
                }
            }
            if (!named_type) {
                const u64 value = parse_integer(type_token, "P3STR_SD::type");
                if (value > 0xFFFF) {
                    throw std::runtime_error("P3STR_SD::type is out of range: " + type_token);
                }
                section.type = static_cast<u16>(value);
            }
            if (fields.count("first") != 0) {
                section.first = field_u16(fields, "first", path, line_number, "P3STR_SD");
            }
            section.has_p3str_sd = true;
        } else if (command == "VRAM_USR") {
            require_only_fields(fields, {"texture", "selector"}, path, line_number, "VRAM_USR");
            auto& section = require_current_section("VRAM_USR", line_number);
            ConfigVramUsr entry;
            entry.texture_path = require_field(fields, "texture", path, line_number, "VRAM_USR");
            entry.selector = field_u32(fields, "selector", path, line_number, "VRAM_USR");
            section.vram_usr.push_back(std::move(entry));
        } else if (command == "SD_FADE") {
            require_only_fields(fields, {"r", "g", "b"}, path, line_number, "SD_FADE");
            auto& section = require_current_section("SD_FADE", line_number);
            if (section.has_fade) {
                throw std::runtime_error("Duplicate SD_FADE in current section");
            }
            section.has_fade = true;
            section.fade_r = field_u8(fields, "r", path, line_number, "SD_FADE");
            section.fade_g = field_u8(fields, "g", path, line_number, "SD_FADE");
            section.fade_b = field_u8(fields, "b", path, line_number, "SD_FADE");
        } else if (command == "SD_FADE_SUB") {
            require_only_fields(fields, {"frame", "alpha"}, path, line_number, "SD_FADE_SUB");
            auto& section = require_current_section("SD_FADE_SUB", line_number);
            ConfigFadeSub sub;
            sub.frame = field_i32(fields, "frame", path, line_number, "SD_FADE_SUB");
            sub.alpha = field_i32(fields, "alpha", path, line_number, "SD_FADE_SUB");
            section.fade_subs.push_back(sub);
        } else if (command == "usrD_word") {
            require_only_fields(fields, {"byte_offset", "value"}, path, line_number, "usrD_word");
            auto& section = require_current_section("usrD_word", line_number);
            const u32 offset = field_u32(fields, "byte_offset", path, line_number, "usrD_word");
            const u32 value = field_u32(fields, "value", path, line_number, "usrD_word");
            if (!section.usrD_words.emplace(offset, value).second) {
                throw std::runtime_error("Duplicate usrD_word at " + hex_value(offset) +
                                         " in current section");
            }
        } else if (command == "ADRD") {
            require_only_fields(fields, {"ftype", "handle", "path", "common", "common_index"}, path,
                                line_number, "ADRD");
            auto& section = require_current_section("ADRD", line_number);
            ConfigResource resource;
            resource.index = static_cast<u32>(section.resources.size());
            resource.ftype =
                parse_named_value<u32>(require_field(fields, "ftype", path, line_number, "ADRD"),
                                       kAdrdFtypeNames, "ADRD::ftype");
            if (fields.count("handle") != 0) {
                resource.handle = field_u32(fields, "handle", path, line_number, "ADRD");
            }
            const auto local = fields.find("path");
            const auto common = fields.find("common");
            const auto common_index = fields.find("common_index");
            const int source_count =
                (local != fields.end()) + (common != fields.end()) + (common_index != fields.end());
            if (source_count != 1) {
                throw std::runtime_error("ADRD needs one of path, common, or common_index at " +
                                         path.string() + ":" + std::to_string(line_number));
            }
            if (local != fields.end()) {
                resource.path = local->second;
                resource.common = -1;
                if (resource.path != "-") {
                    int next_order = 0;
                    for (const auto& existing : section.resources) {
                        if (existing.data_order >= 0) {
                            next_order = std::max(next_order, existing.data_order + 1);
                        }
                    }
                    resource.data_order = next_order;
                }
            } else if (common != fields.end()) {
                resource.path = "-";
                resource.common_path = common->second;
            } else {
                resource.path = "-";
                resource.common = field_i32(fields, "common_index", path, line_number, "ADRD");
            }
            section.resources.push_back(std::move(resource));
        } else {
            throw std::runtime_error("Unknown config command '" + command + "' at " +
                                     path.string() + ":" + std::to_string(line_number));
        }
    }

    if (config.p3srt_od.size() > 0xFFFF) {
        throw std::runtime_error("P3SRT_OD count exceeds the P3STR 16-bit field");
    }
    const u64 od_end = 0x110 + config.p3srt_od.size() * 0x20ull;
    config.read_size = static_cast<u32>(align_up(od_end, kSectorSize));
    if (config.buf_size < config.read_size) {
        throw std::runtime_error("P3STR::buf_size is smaller than the loaded header");
    }

    std::map<std::string, ConfigSection*> sections_by_name;
    for (auto& section : config.sections) {
        if (section.name.empty()) {
            throw std::runtime_error("A section has no name");
        }
        if (!sections_by_name.emplace(section.name, &section).second) {
            throw std::runtime_error("Duplicate section name '" + section.name + "'");
        }
    }

    for (auto& [section_name, scenes] : pending_scene_lists) {
        const auto found = sections_by_name.find(section_name);
        if (found == sections_by_name.end()) {
            throw std::runtime_error("SCENE_SECTION name '" + section_name + "' does not exist");
        }
        auto& match = *found->second;
        if (!match.scenes.empty()) {
            throw std::runtime_error("Scene data for '" + section_name +
                                     "' was defined more than once");
        }
        for (size_t i = 0; i < scenes.size(); ++i) {
            scenes[i].index = static_cast<u32>(i);
        }
        match.scenes = std::move(scenes);
    }

    for (auto& od : config.p3srt_od) {
        if (od.data_ref.empty()) {
            continue;
        }
        if (od.data_ref == "none") {
            od.adr = 0;
            continue;
        }
        const auto found = sections_by_name.find(od.data_ref);
        if (found == sections_by_name.end()) {
            throw std::runtime_error("P3SRT_OD data section '" + od.data_ref + "' does not exist");
        }
        od.adr = found->second->trpos;
    }

    for (auto& section : config.sections) {
        if (section.type == format::OD_SCENE) {
            if (!section.usrD_words.empty() || !section.vram_usr.empty() || section.has_fade ||
                !section.fade_subs.empty()) {
                throw std::runtime_error(
                    "OD_SCENE cannot contain VRAM_USR, SD_FADE, or usrD_word records");
            }
            section.usrDsize = static_cast<u32>(static_cast<u64>(section.scenes.size()) *
                                                sizeof(format::SD_SCENE));
            section.Dcnt = static_cast<u32>(section.scenes.size());
        } else if (section.type == format::OD_VRAM) {
            if (!section.scenes.empty() || section.has_fade || !section.fade_subs.empty()) {
                throw std::runtime_error("OD_VRAM usrD cannot mix with scene/fade records");
            }
            u64 usr_size = static_cast<u64>(section.resources.size()) * 4;
            for (const auto& [offset, value] : section.usrD_words) {
                (void)value;
                usr_size = std::max(usr_size, static_cast<u64>(offset) + 4);
            }
            section.usrDsize = static_cast<u32>(usr_size);
            section.Dcnt = static_cast<u32>(section.resources.size());
        } else if (section.type == format::OD_FADE) {
            if (!section.scenes.empty() || !section.vram_usr.empty() ||
                !section.usrD_words.empty()) {
                throw std::runtime_error(
                    "OD_FADE usrD cannot mix with scene/VRAM/raw usrD records");
            }
            if (!section.has_fade) {
                throw std::runtime_error("OD_FADE section '" + section.name +
                                         "' is missing SD_FADE");
            }
            section.usrDsize = static_cast<u32>(sizeof(format::SD_FADE) +
                                                static_cast<u64>(section.fade_subs.size()) *
                                                    sizeof(format::SD_FADE_SUB));
            section.Dcnt = static_cast<u32>(section.fade_subs.size());
        } else {
            if (!section.scenes.empty() || !section.vram_usr.empty() || section.has_fade ||
                !section.fade_subs.empty()) {
                throw std::runtime_error(
                    "SD_SCENE, VRAM_USR, and SD_FADE records do not match this P3STR_SD type");
            }
            u64 usr_size = 0;
            for (const auto& [offset, value] : section.usrD_words) {
                (void)value;
                usr_size = std::max(usr_size, static_cast<u64>(offset) + 4);
            }
            section.usrDsize = static_cast<u32>(usr_size);
            section.Dcnt = static_cast<u32>(section.resources.size());
        }
    }

    ConfigSection* common_section = nullptr;
    for (const auto& od : config.p3srt_od) {
        if (od.od_type != format::OD_COMMON || od.data_ref == "none") {
            continue;
        }
        const auto found = sections_by_name.find(od.data_ref);
        if (found != sections_by_name.end()) {
            common_section = found->second;
        }
    }
    if (common_section == nullptr) {
        for (auto& section : config.sections) {
            if (section.type == format::OD_COMMON) {
                common_section = &section;
            }
        }
    }

    const auto normalized_path = [](const std::string& value) {
        return fs::path(value).lexically_normal().generic_string();
    };

    const auto find_local_index = [&](const ConfigSection& section,
                                      const std::string& wanted_path) -> s32 {
        const std::string wanted = normalized_path(wanted_path);
        for (const auto& resource : section.resources) {
            if (resource.common < 0 && resource.path != "-" &&
                normalized_path(resource.path) == wanted) {
                return static_cast<s32>(resource.index);
            }
        }
        return -1;
    };

    for (auto& section : config.sections) {
        for (auto& resource : section.resources) {
            if (resource.common_path.empty()) {
                continue;
            }
            if (common_section == nullptr) {
                throw std::runtime_error("ADRD common path has no OD_COMMON table");
            }
            const s32 index = find_local_index(*common_section, resource.common_path);
            if (index < 0) {
                throw std::runtime_error("ADRD common path '" + resource.common_path +
                                         "' was not found");
            }
            resource.common = index;
        }
    }

    const auto find_resource = [](const ConfigSection& section,
                                  s32 index) -> const ConfigResource* {
        if (index < 0 || static_cast<size_t>(index) >= section.resources.size()) {
            return nullptr;
        }
        return &section.resources[static_cast<size_t>(index)];
    };

    const auto resolve_scene_path = [&](const ConfigSection& section, const std::string& role,
                                        const std::string& wanted_path) -> s32 {
        const std::string wanted = normalized_path(wanted_path);
        for (const auto& local : section.resources) {
            const ConfigResource* resolved = &local;
            if (local.common >= 0) {
                if (common_section == nullptr) {
                    continue;
                }
                resolved = find_resource(*common_section, local.common);
                if (resolved == nullptr) {
                    continue;
                }
            }
            if (resolved->path != "-" && normalized_path(resolved->path) == wanted) {
                return static_cast<s32>(local.index);
            }
        }
        throw std::runtime_error("SD_SCENE field '" + role + "' path '" + wanted_path +
                                 "' was not found");
    };

    const auto set_scene_ref = [&](const ConfigSection& section, ConfigSdScene& scene,
                                   const char* role, bool adr1) {
        if ((adr1 && scene.raw_adr1) || (!adr1 && scene.raw_adr2)) {
            return;
        }
        const auto found = scene.references.find(role);
        if (found == scene.references.end()) {
            return;
        }
        const s32 index = resolve_scene_path(section, role, found->second);
        if (adr1) {
            scene.adr1num = index;
        } else {
            scene.adr2num = index;
        }
    };

    for (auto& section : config.sections) {
        if (section.type == format::OD_VRAM) {
            for (const auto& vram : section.vram_usr) {
                const s32 index = find_local_index(section, vram.texture_path);
                if (index < 0) {
                    throw std::runtime_error("VRAM_USR texture path '" + vram.texture_path +
                                             "' was not found");
                }
                section.usrD_words[static_cast<u32>(index) * 4] = vram.selector;
            }
        }

        for (auto& scene : section.scenes) {
            std::set<std::string> allowed;
            switch (scene.type) {
            case format::STE_MDL:
                allowed = {"model"};
                set_scene_ref(section, scene, "model", true);
                break;
            case format::STE_ANI:
                allowed = {"model", "animation"};
                set_scene_ref(section, scene, "model", true);
                set_scene_ref(section, scene, "animation", false);
                break;
            case format::STE_ANIPOS:
                allowed = {"model", "position_animation"};
                set_scene_ref(section, scene, "model", true);
                set_scene_ref(section, scene, "position_animation", false);
                break;
            case format::STE_CAM:
                allowed = {"camera"};
                set_scene_ref(section, scene, "camera", true);
                break;
            case format::STE_TM2:
                allowed = {"texture"};
                set_scene_ref(section, scene, "texture", true);
                break;
            case format::STE_CL2:
                allowed = {"cl2_a", "cl2_b"};
                set_scene_ref(section, scene, "cl2_a", true);
                set_scene_ref(section, scene, "cl2_b", false);
                break;
            default:
                if (!scene.references.empty()) {
                    throw std::runtime_error("Unknown SD_SCENE type cannot use named path fields");
                }
                break;
            }

            for (const auto& [role, path_value] : scene.references) {
                (void)path_value;
                if (allowed.count(role) == 0) {
                    throw std::runtime_error("Unexpected SD_SCENE path field '" + role + "' for " +
                                             named_value(scene.type, kSceneTypeNames));
                }
            }
        }
    }
    return config;
}

} // namespace ptr2::detail
