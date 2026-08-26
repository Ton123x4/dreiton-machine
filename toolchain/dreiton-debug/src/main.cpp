#include "debug_client.h"

#include <stdext/arg_parser.hpp>
#include <stdext/console.hpp>
#include <stdext/forge.hpp>
#include <stdext/logger.hpp>

#include <cstdio>
#include <exception>
#include <format>
#include <stdexcept>

static const char k_helpMessage[] = {
    #embed "./assets/help/dreiton-debug.txt"
    , 0
};

void printHelp() {
    std::printf("%s\n", k_helpMessage);
}

void printVersion() {
    stdext::forge::print_build_info("Dreiton Debug");
}

int main(int argc, char** argv) {
    stdext::init_console();

    try {
        auto arg_parser = stdext::arg_parser(argc, argv);
        auto server_host = "127.0.0.1";
        auto server_port = 2026;

        while (!arg_parser.is_end()) {
            if (arg_parser.match({ "-v", "--version" })) {
                printVersion();
            }
            else if (arg_parser.match({ "-h", "--help" })) {
                printHelp();
            }
            else if (arg_parser.match({ "--host" })) {
                server_host = arg_parser.expect("expected a host after --host");
            }
            else if (arg_parser.match({ "--port" })) {
                server_port = std::stoi(arg_parser.expect("expected a port number after --port"));
            }
            else {
                throw std::invalid_argument(std::format("unexpected argument: {}", arg_parser.next()));
            }
        }

        startDebugger(server_host, server_port);
        return 0;
    }
    catch (const stdext::missing_argument& error) {
        stdext::println(stdext::ansi_color::red, "ArgumentError: {}", error.what());
    }
    catch (const std::invalid_argument& error) {
        stdext::println(stdext::ansi_color::red, "ArgumentError: Failed to convert number.");
    }
    catch (const std::runtime_error& error) {
        stdext::println(stdext::ansi_color::red, "RuntimeError: {}", error.what());
    }
    catch (const std::exception& error) {
        stdext::println(stdext::ansi_color::red, "UnknownError: {}", error.what());
    }

    return 1;
}
