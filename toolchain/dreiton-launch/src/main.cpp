#include "launcher.h"

#include <stdext/arg_parser.hpp>
#include <stdext/console.hpp>
#include <stdext/forge.hpp>
#include <stdext/logger.hpp>

#include <cstdio>
#include <exception>
#include <stdexcept>

static const char k_helpMessage[] = {
#ifdef DREITON_INSPECT_BUILD
    #embed "./assets/help/dreiton-inspect.txt"
#else
    #embed "./assets/help/dreiton-launch.txt"
#endif
    , 0
};

void printHelp() {
    std::printf("%s\n", k_helpMessage);
}

void printVersion() {
    stdext::forge::print_build_info("Dreiton Launcher");
}

int main(int argc, char** argv) {
    stdext::init_console();

    if (argc == 1) {
        printHelp();
        return 0;
    }

    try {
        auto arg_parser = stdext::arg_parser(argc, argv);
        auto launcher_config = LauncherConfig();

        launcher_config.call_stack = 0xFFFF;
        launcher_config.register_stack = 0xFFFF;
        launcher_config.module_file = nullptr;
        launcher_config.entrypoint = "main";

#ifdef DREITON_INSPECT_BUILD
        launcher_config.server_host = "127.0.0.1";
        launcher_config.server_port = 2026;
#endif

        while (!arg_parser.is_end()) {
            if (arg_parser.match({ "-v", "--version" })) {
                printVersion();
            }
            else if (arg_parser.match({ "-h", "--help" })) {
                printHelp();
            }
#ifdef DREITON_INSPECT_BUILD
            else if (arg_parser.match({ "--host" })) {
                launcher_config.server_host = arg_parser.expect("expected a host after --host");
            }
            else if (arg_parser.match({ "--port" })) {
                launcher_config.server_port = std::stoi(arg_parser.expect("expected a port number after --port"));
            }
#endif
            else if (arg_parser.match({ "-cs", "--call-stack" })) {
                launcher_config.call_stack = std::stoi(arg_parser.expect("expected a size after --call-stack"));
            }
            else if (arg_parser.match({ "-rs", "--register-stack" })) {
                launcher_config.register_stack = std::stoi(arg_parser.expect("expected a size after --register-stack"));
            }
            else if (arg_parser.match({ "-M", "--module" })) {
                launcher_config.module_file = arg_parser.expect("expected a file path after --module");
            }
            else if (arg_parser.match({ "-E", "--entrypoint" })) {
                launcher_config.entrypoint = arg_parser.expect("you need to specify the entrypoint name");
            }
            else {
                launcher_config.arguments.push_back(arg_parser.next());
            }
        }

        if (launcher_config.module_file == nullptr) {
            throw stdext::missing_argument("expected a module file to run");
        }

        return startLauncher(launcher_config);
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
