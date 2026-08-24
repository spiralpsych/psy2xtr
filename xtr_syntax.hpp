#ifndef PTR2_XTR_SYNTAX_HPP
#define PTR2_XTR_SYNTAX_HPP

#include "xtr_internal.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace ptr2::detail {

struct ConfigTextField {
    std::string name;
    std::string value;
    size_t line = 0;
    size_t column = 0;
};

struct ConfigTextRecord {
    std::string name;
    std::vector<ConfigTextField> fields;
    size_t line = 0;
    size_t column = 0;
    bool has_fields = false;
};

struct ConfigTextDocument {
    std::string version;
    std::vector<ConfigTextRecord> records;
};

ConfigTextDocument parse_config_text(const fs::path& path);

} // namespace ptr2::detail

#endif
