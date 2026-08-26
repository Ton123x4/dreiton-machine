// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "decoder.h"
#include "image/reader.h"

#include <stdext/arg_parser.hpp>
#include <stdext/console.hpp>
#include <stdext/filesystem.hpp>
#include <stdext/forge.hpp>
#include <stdext/fstream.hpp>
#include <stdext/memory.hpp>
#include <stdext/string.hpp>

#include <stdexcept>

struct DumpOptions {
    bool dump_header = false;
    bool dump_relocs = false;
    bool dump_locals = false;
    bool dump_lines = false;
    bool dump_constants = false;
    bool dump_functions = false;
    bool dump_payload = false;
};

static const char k_helpMessage[] = {
    #embed "./assets/help/dreiton-dump.txt"
    , 0
};

void printHelp() {
    std::printf("%s\n", k_helpMessage);
}

void printVersion() {
    stdext::forge::print_build_info("Dreiton Dump");
}

void dumpObject(const DumpOptions& options, const std::string& object_file) {
    auto image_bytes = Image::LoadModule(object_file);

    if (options.dump_header) {
        PrintHeader(image_bytes);
    }

    if (options.dump_relocs) {
        PrintRelocations(image_bytes);
    }

    if (options.dump_locals) {
        PrintLocals(image_bytes);
    }

    if (options.dump_lines) {
        PrintLines(image_bytes);
    }

    if (options.dump_constants) {
        DumpConstants(image_bytes);
    }

    if (options.dump_functions) {
        if (options.dump_payload) {
            DumpFunctions(image_bytes);
        }
        else {
            PrintFunctions(image_bytes);
        }
    }
}

int main(int argc, char* argv[]) {
    stdext::init_console();

    if (argc == 1) {
        printHelp();
        return EXIT_SUCCESS;
    }

    try {
        auto arg_parser = stdext::arg_parser(argc, argv);
        auto input_file = std::string();
        auto options = DumpOptions();

        while (!arg_parser.is_end()) {
            if (arg_parser.match({ "--help" })) {
                printHelp();
            }
            else if (arg_parser.match({ "--version" })) {
                printVersion();
            }
            else if (arg_parser.match({ "-h", "--header" })) {
                options.dump_header = true;
            }
            else if (arg_parser.match({ "-r", "--relocs" })) {
                options.dump_relocs = true;
            }
            else if (arg_parser.match({ "-l", "--locals" })) {
                options.dump_locals = true;
            }
            else if (arg_parser.match({ "-L", "--lines" })) {
                options.dump_lines = true;
            }
            else if (arg_parser.match({ "-c", "--constants" })) {
                options.dump_constants = true;
            }
            else if (arg_parser.match({ "-f", "--functions" })) {
                options.dump_functions = true;
            }
            else if (arg_parser.match({ "-p", "--payload" })) {
                options.dump_payload = true;
            }
            else if (input_file.empty()) {
                input_file = arg_parser.next();
            }
            else {
                throw std::invalid_argument(std::format("more than one input file was specified: '{}'", arg_parser.next()));
            }
        }

        if (input_file.empty()) {
            throw std::invalid_argument("no input file specified");
        }

        dumpObject(options, input_file);
        return EXIT_SUCCESS;
    }
    catch (const std::invalid_argument& error) {
        stdext::println(stdext::ansi_color::bright_red, "argument error: {}", error.what());
    }
    catch (const std::runtime_error& error) {
        stdext::println(stdext::ansi_color::bright_red, "error: {}", error.what());
    }
    catch (...) {
        stdext::println(stdext::ansi_color::bright_red, "internal error: this is probably a bug");
    }

    return EXIT_FAILURE;
}
