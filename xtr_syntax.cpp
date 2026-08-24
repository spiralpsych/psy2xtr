#include "xtr_syntax.hpp"

#include <peglib.h>

#include <any>
#include <string_view>
#include <utility>

namespace ptr2::detail {
namespace {

constexpr const char* kConfigGrammar = R"PEG(
    Document    <- Magic Record*
    Magic       <- 'PTR2_XTR_TEXT' Integer
    Record      <- Command Fields?
    Fields      <- '{' (Field (',' Field)* ','?)? '}'
    Field       <- FieldName ':' Value
    Value       <- String / Bare
    Command     <- < Identifier >
    FieldName   <- < Identifier >
    Integer     <- < '-'? ('0x'i [0-9a-f]+ / [0-9]+) >
    Bare        <- < [^,}# \t\r\n]+ >
    String      <- < '"' ('\\' . / [^"\\\r\n])* '"' >
    Identifier  <- [A-Za-z_][A-Za-z0-9_]*
    Comment     <- '#' [^\r\n]*
    %whitespace <- ([ \t\r\n] / Comment)*
)PEG";

static std::string config_unquote(std::string_view token) {
    std::string result;
    result.reserve(token.size() >= 2 ? token.size() - 2 : 0);
    for (size_t i = 1; i + 1 < token.size(); ++i) {
        if (token[i] == '\\' && i + 2 < token.size()) {
            ++i;
        }
        result.push_back(token[i]);
    }
    return result;
}

} // namespace

ConfigTextDocument parse_config_text(const fs::path& path) {
    Bytes data = read_file(path);
    std::string text(reinterpret_cast<const char*>(data.data()), data.size());

    peg::parser parser;
    std::string grammar_error;
    parser.set_logger([&](size_t line, size_t column, const std::string& message) {
        if (grammar_error.empty()) {
            grammar_error = std::to_string(line) + ":" + std::to_string(column) + ": " + message;
        }
    });
    if (!parser.load_grammar(kConfigGrammar)) {
        throw std::runtime_error("grammar error: " + grammar_error);
    }

    parser["Command"] = [](const peg::SemanticValues& values) { return values.token_to_string(); };
    parser["FieldName"] = [](const peg::SemanticValues& values) {
        return values.token_to_string();
    };
    parser["Integer"] = [](const peg::SemanticValues& values) { return values.token_to_string(); };
    parser["Bare"] = [](const peg::SemanticValues& values) { return values.token_to_string(); };
    parser["String"] = [](const peg::SemanticValues& values) {
        return config_unquote(values.token());
    };
    parser["Value"] = [](const peg::SemanticValues& values) {
        return std::any_cast<std::string>(values[0]);
    };
    parser["Field"] = [](const peg::SemanticValues& values) {
        const auto [line, column] = values.line_info();
        ConfigTextField field;
        field.name = std::any_cast<std::string>(values[0]);
        field.value = std::any_cast<std::string>(values[1]);
        field.line = line;
        field.column = column;
        return field;
    };
    parser["Fields"] = [](const peg::SemanticValues& values) {
        return values.transform<ConfigTextField>();
    };
    parser["Record"] = [](const peg::SemanticValues& values) {
        const auto [line, column] = values.line_info();
        ConfigTextRecord record;
        record.name = std::any_cast<std::string>(values[0]);
        record.line = line;
        record.column = column;
        record.has_fields = values.size() == 2;
        if (record.has_fields) {
            record.fields = std::any_cast<std::vector<ConfigTextField>>(values[1]);
        }
        return record;
    };
    parser["Magic"] = [](const peg::SemanticValues& values) {
        return std::any_cast<std::string>(values[0]);
    };
    parser["Document"] = [](const peg::SemanticValues& values) {
        ConfigTextDocument document;
        document.version = std::any_cast<std::string>(values[0]);
        for (size_t i = 1; i < values.size(); ++i) {
            document.records.push_back(std::any_cast<ConfigTextRecord>(values[i]));
        }
        return document;
    };

    std::string parse_error;
    parser.set_logger([&](size_t line, size_t column, const std::string& message) {
        if (parse_error.empty()) {
            parse_error = path.string() + ":" + std::to_string(line) + ":" +
                          std::to_string(column) + ": " + message;
        }
    });

    ConfigTextDocument document;
    if (!parser.parse(text, document, path.string().c_str())) {
        if (parse_error.empty()) {
            parse_error = "Invalid config syntax in " + path.string();
        }
        throw std::runtime_error(parse_error);
    }
    return document;
}

} // namespace ptr2::detail
