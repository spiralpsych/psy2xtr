#include "xtr.hpp"

#include <exception>
#include <iostream>
#include <string_view>

namespace {

void usage(std::string_view program) {
    std::cerr << "psy2xtr - By spiralpsych, originally made by Zungle\n\n"
              << "Usage:\n"
              << "  " << program << " info <input.xtr>\n"
              << "  " << program << " extract <input.xtr> <output_dir> [--force]\n"
              << "  " << program << " build <input_dir> <output.xtr> [--force]\n"
              << "  " << program << " compare <first.xtr> <second.xtr>\n";
}

bool has_force(int argc, char** argv, int start) {
    for (int i = start; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == "--force" || argument == "-f") {
            return true;
        }
    }
    return false;
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            usage(argv[0]);
            return 1;
        }

        const std::string_view command = argv[1];
        if (command == "info") {
            if (argc != 3) {
                usage(argv[0]);
                return 1;
            }
            ptr2::print_info(argv[2]);
            return 0;
        }

        if (command == "extract" || command == "x") {
            if (argc < 4) {
                usage(argv[0]);
                return 1;
            }
            ptr2::extract_xtr(argv[2], argv[3], has_force(argc, argv, 4));
            return 0;
        }

        if (command == "build" || command == "b") {
            if (argc < 4) {
                usage(argv[0]);
                return 1;
            }
            ptr2::build_xtr(argv[2], argv[3], has_force(argc, argv, 4));
            return 0;
        }

        if (command == "compare" || command == "cmp") {
            if (argc != 4) {
                usage(argv[0]);
                return 1;
            }
            return ptr2::compare_files(argv[2], argv[3], true) ? 0 : 2;
        }

        usage(argv[0]);
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
