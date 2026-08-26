// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "image/writer.h"
#include "linker/linker.h"

#include <stdext/arg_parser.hpp>
#include <stdext/console.hpp>
#include <stdext/forge.hpp>
#include <stdext/fstream.hpp>
#include <stdext/memory.hpp>
#include <stdext/string.hpp>

static const char k_helpMessage[] = {
    #embed "./assets/help/dreiton-link.txt"
    , 0
};

void printHelp() {
    std::printf("%s\n", k_helpMessage);
}

void printVersion() {
    stdext::forge::print_build_info("Dreiton Linker");
}

void mergeModules(const std::vector<stdext::fs::path>& objects, const std::string& output_file) {
    auto stream = stdext::file::open(output_file, "wb");

    if (stream == nullptr) {
        throw std::runtime_error(std::format("failed to open output file: '{}'", output_file));
    }

    auto output = stdext::make_safe(stream, stdext::file::close);
    auto entries = Linker::LinkObjects(objects);

    Image::GenerateModule(entries, stream);
}

void mergeModules(const std::string& objects_dir, const std::string& output_file) {
    std::vector<stdext::fs::path> objects;

    for (auto& entry : stdext::fs::directory_iterator(objects_dir)) {
        if (entry.is_regular_file()) {
            objects.push_back(entry);
        }
    }

    mergeModules(objects, output_file);
}

int main(int argc, char* argv[]) {
    stdext::init_console();

    if (argc == 1) {
        printHelp();
        return EXIT_SUCCESS;
    }

    try {
        auto arg_parser = stdext::arg_parser(argc, argv);
        auto input_files = std::vector<std::string>();
        auto output_file = std::string("Payload.kit");

        while (!arg_parser.is_end()) {
            if (arg_parser.match({ "-v", "--version" })) {
                printVersion();
            }
            else if (arg_parser.match({ "-h", "--help" })) {
                printHelp();
            }
            else if (arg_parser.match({ "-o", "--output" })) {
                output_file = stdext::string::trim(arg_parser.expect("output file name expected"));
            }
            else {
                input_files.push_back(arg_parser.next());
            }
        }

        if (output_file.empty()) {
            throw std::invalid_argument("output file name cannot be empty");
        }

        if (input_files.empty()) {
            throw std::invalid_argument("no input files or directory specified");
        }

        if (input_files.size() == 1 && stdext::fs::is_directory(input_files[0])) {
            mergeModules(input_files[0], output_file);
        }
        else {
            std::vector<stdext::fs::path> objects;

            for (auto& input : input_files) {
                if (!stdext::fs::exists(input)) {
                    throw std::invalid_argument(std::format("input file does not exist: '{}'", input));
                }

                objects.push_back(input);
            }

            mergeModules(objects, output_file);
        }

        return EXIT_SUCCESS;
    }
    catch (const std::invalid_argument& error) {
        stdext::println(stdext::ansi_color::bright_red, "argument error: {}", error.what());
    }
    catch (const Linker::LinkError& error) {
        stdext::println(stdext::ansi_color::bright_red, "linker error: {}", error.what());
    }
    catch (const std::exception& error) {
        stdext::println(stdext::ansi_color::bright_red, "unexpected error: {}", error.what());
    }
    catch (...) {
        stdext::println(stdext::ansi_color::bright_red, "internal error: this is probably a bug");
    }

    return EXIT_FAILURE;
}
