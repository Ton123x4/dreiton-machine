// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "assembler/codegen.h"
#include "assembler/parser.h"
#include "image/writer.h"

#include <stdext/arg_parser.hpp>
#include <stdext/console.hpp>
#include <stdext/filesystem.hpp>
#include <stdext/forge.hpp>
#include <stdext/fstream.hpp>
#include <stdext/scanner.hpp>
#include <stdext/string.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>

static const char k_helpMessage[] = {
    #embed "./assets/help/dreiton-asm.txt"
    , 0
};

void printHelp() {
    std::printf("%s\n", k_helpMessage);
}

void printVersion() {
    stdext::forge::print_build_info("Dreiton Assembler");
}

void printSyntaxError(const stdext::syntax_error& error) {
    auto& tokenLoc = error.token.loc;
    auto tokenSite = std::format("{}:{}:{}", tokenLoc.filepath, tokenLoc.row, tokenLoc.column);

    stdext::println(stdext::ansi_color::bright_red, "{}: {}", tokenSite, error.what());
}

void assemblePayload(const std::string& input_file, const std::string& output_file) {
    if (!stdext::fs::is_regular_file(input_file)) {
        throw std::runtime_error(std::format("assembler error: input file not found: '{}'", input_file));
    }

    auto output_stream = stdext::make_safe(stdext::file::open(output_file, "wb"), stdext::file::close);

    if (output_stream == nullptr) {
        throw std::runtime_error(std::format("assembler error: failed to open output file: '{}'", output_file));
    }

    auto parser = Assembler::ParseFile(input_file);
    auto entries = Assembler::GenerateCode(parser);
    auto payload = Image::GenerateModule(entries);
    auto written = stdext::file::write(output_stream.get(), payload.data(), payload.size());

    if (written != payload.size()) {
        throw std::runtime_error(std::format("assembler error: failed to write payload to '{}' ({} of {} bytes written)", output_file, written, payload.size()));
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
            else if (input_file.empty()) {
                input_file = stdext::string::trim(arg_parser.next());
            }
            else {
                throw std::invalid_argument(std::format("more than one input file was specified: '{}'", arg_parser.next()));
            }
        }

        if (input_file.empty()) {
            throw std::invalid_argument("no input file was specified");
        }

        if (output_file.empty()) {
            throw std::invalid_argument("output file name cannot be empty");
        }

        assemblePayload(input_file, output_file);
        return EXIT_SUCCESS;
    }
    catch (const std::invalid_argument& error) {
        stdext::println(stdext::ansi_color::bright_red, "error: argument error: {}", error.what());
    }
    catch (const stdext::syntax_error& error) {
        printSyntaxError(error);
    }
    catch (const Assembler::CodeGenError& error) {
        stdext::println(stdext::ansi_color::bright_red, "error: failed to generate module: {}", error.what());
    }
    catch (const Image::WriterError& error) {
        stdext::println(stdext::ansi_color::bright_red, "error: failed to write module: {}", error.what());
    }
    catch (...) {
        stdext::println(stdext::ansi_color::bright_red, "internal error: this is probably a bug");
    }

    return EXIT_FAILURE;
}
