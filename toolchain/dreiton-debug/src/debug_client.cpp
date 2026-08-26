#include "debug_client.h"

#include "ddebug/debug.h"

#include <stdext/console.hpp>
#include <stdext/hash_map.hpp>
#include <stdext/logger.hpp>
#include <stdext/string.hpp>

#include <format>
#include <stdexcept>
#include <string>

static const stdext::hash_map<std::string, Debug::RequestCode> kRequestCommands = {
    { "status", Debug::RequestCode::Status },
    { "trace", Debug::RequestCode::Trace },
    { "locals", Debug::RequestCode::Locals },
    { "dump", Debug::RequestCode::Bytecode },
    { "bytecode", Debug::RequestCode::Bytecode },
    { "run", Debug::RequestCode::Execute },
    { "continue", Debug::RequestCode::Continue },
    { "step", Debug::RequestCode::Step },
    { "stop", Debug::RequestCode::Stop },
    { "break", Debug::RequestCode::Break },
    { "list", Debug::RequestCode::List },
    { "clear", Debug::RequestCode::Clear }
};

static const stdext::hash_map<Debug::ResponseCode, stdext::ansi_color> kResponseColors = {
    { Debug::ResponseCode::Fatal, stdext::ansi_color::red },
    { Debug::ResponseCode::Error, stdext::ansi_color::red },
    { Debug::ResponseCode::Warn, stdext::ansi_color::bright_yellow },
    { Debug::ResponseCode::Success, stdext::ansi_color::bright_white },
};

static auto processArgument() -> std::pair<std::string, std::string> {
    auto parts = stdext::string::split(stdext::prompt(""), " ");

    if (parts.size() == 1) {
        return std::make_pair(parts[0], "");
    }

    return std::make_pair(parts[0], parts[1]);
}

static void buildStepRequest(const std::string& argument, Debug::TransportData& request) {
    if (argument.empty()) {
        request.insert("steps", "1");
        return;
    }

    size_t parsed_chars = 0;
    auto steps = std::stoi(argument, &parsed_chars);

    if (parsed_chars != argument.size() || steps <= 0) {
        throw std::runtime_error(std::format("Invalid arguments for 'step': expected a positive integer, got '{}'.", argument));
    }

    request.insert("steps", argument);
}

static void buildStopRequest(const std::string& argument, Debug::TransportData& request) {
    auto source_site = stdext::string::split(argument, ':');

    if (source_site.size() != 2 || source_site[0].empty() || source_site[1].empty()) {
        throw std::runtime_error(std::format("Invalid arguments for 'stop': expected 'file:line', got '{}'.", argument));
    }

    request.insert("file", source_site[0]);
    request.insert("line", source_site[1]);
}

static void buildBreakRequest(const std::string& argument, Debug::TransportData& request) {
    auto source_site = stdext::string::split(argument, ':');

    if (source_site.empty() || source_site[0].empty()) {
        throw std::runtime_error(std::format("Invalid arguments for 'break': expected 'name[:offset]', got '{}'.", argument));
    }

    request.insert("name", source_site[0]);

    if (source_site.size() > 1) {
        if (source_site[1].empty()) {
            throw std::runtime_error(std::format("Invalid arguments for 'break': expected 'name[:offset]', got '{}'.", argument));
        }

        request.insert("offset", source_site[1]);
    }
}

static void buildClearRequest(const std::string& argument, Debug::TransportData& request) {
    if (argument.empty()) {
        throw std::runtime_error("Invalid arguments for 'clear': expected a breakpoint key.");
    }

    request.insert("key", argument);
}

static void buildRequest(const std::string& argument, Debug::RequestCode request_code, Debug::TransportData& request) {
    switch (request_code) {
        case Debug::RequestCode::Step:
            buildStepRequest(argument, request);
            break;

        case Debug::RequestCode::Stop:
            buildStopRequest(argument, request);
            break;

        case Debug::RequestCode::Break:
            buildBreakRequest(argument, request);
            break;

        case Debug::RequestCode::Clear:
            buildClearRequest(argument, request);
            break;

        default:
            break;
    }
}

static void printErrorMessage(const Debug::TransportData& response_data) {
    if (response_data.contains("message")) {
        stdext::error("{}", response_data.get_value("message"));
    }
    else {
        stdext::error("Request failed: server returned no error message.");
    }
}

static void printWarnMessage(const Debug::TransportData& response_data) {
    if (response_data.contains("message")) {
        stdext::warn("{}", response_data.get_value("message"));
    }
}

static void printSuccessMessage(const Debug::TransportData& response_data) {
    if (response_data.contains("message")) {
        stdext::success("{}", response_data.get_value("message"));
    }
}

static void printMessage(Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    switch (response_code) {
        case Debug::ResponseCode::Error:
            printErrorMessage(response_data);
            break;

        case Debug::ResponseCode::Warn:
            printWarnMessage(response_data);
            break;

        case Debug::ResponseCode::Success:
            printSuccessMessage(response_data);
            break;

        default:
            throw std::runtime_error(std::format("Invalid response code: {}.", static_cast<int>(response_code)));
    }
}

static void printStatus(Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    if (!response_data.contains("status_message") || !response_data.contains("status_code") || !response_data.contains("error_message") || !response_data.contains("error_code")) {
        throw std::runtime_error("Malformed response: missing status/error fields.");
    }

    auto text_color = kResponseColors.at(response_code);

    stdext::println(text_color, "Status: {} ({})", response_data.get_value("status_message"), response_data.get_value("status_code"));
    stdext::println(text_color, "Error: {} ({})", response_data.get_value("error_message"), response_data.get_value("error_code"));
}

static void printCallStack(Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    if (response_data.contains("call_stack")) {
        auto text_color = kResponseColors.at(response_code);
        auto frame_names = response_data.get_values("call_stack");

        for (int index = 0; index < frame_names.size(); index++) {
            stdext::println(text_color, "[{}] {}", index, frame_names[index]);
        }
    }
}

static void printLocals(Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    if (response_data.contains("locals")) {
        auto text_color = kResponseColors.at(response_code);
        auto register_values = response_data.get_values("locals");

        for (int index = 0; index < register_values.size(); index++) {
            auto local_text = stdext::fg_color(stdext::ansi_color::green, std::format("${}", index));
            auto value_text = stdext::fg_color(stdext::ansi_color::bright_yellow, register_values[index]);

            stdext::println(text_color, "{} = {}", local_text, value_text);
        }
    }
}

static void printBytecode(Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    if (response_data.contains("instruction")) {
        auto text_color = kResponseColors.at(response_code);
        auto instruction_offset = stdext::fg_color(stdext::ansi_color::green, response_data.get_value("offset"));
        auto instruction_decoded = stdext::fg_color(stdext::ansi_color::bright_yellow, response_data.get_value("instruction"));

        stdext::println("{}: {}", instruction_offset, instruction_decoded);
    }
}

static void printExecute(Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    if (response_code != Debug::ResponseCode::Success) {
        printStatus(response_code, response_data);

        stdext::println();

        printCallStack(response_code, response_data);
    }
}

static void printList(Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    if (response_data.contains("breakpoints")) {
        auto text_color = kResponseColors.at(response_code);
        auto breakpoint_names = response_data.get_values("breakpoints");

        for (int index = 0; index < breakpoint_names.size(); index++) {
            stdext::println(text_color, "[{}] {}", index, breakpoint_names[index]);
        }
    }
}

static void handleRequestResult(Debug::RequestCode request_code, Debug::ResponseCode response_code, const Debug::TransportData& response_data) {
    switch (request_code) {
        case Debug::RequestCode::Status:
            printStatus(response_code, response_data);
            break;

        case Debug::RequestCode::Trace:
            printCallStack(response_code, response_data);
            break;

        case Debug::RequestCode::Locals:
            printLocals(response_code, response_data);
            break;

        case Debug::RequestCode::Bytecode:
            printBytecode(response_code, response_data);
            break;

        case Debug::RequestCode::Execute:
        case Debug::RequestCode::Continue:
        case Debug::RequestCode::Step:
            printExecute(response_code, response_data);
            break;

        case Debug::RequestCode::List:
            printList(response_code, response_data);
            break;

        default:
            printMessage(response_code, response_data);
            break;
    }
}

void startDebugger(const char* server_host, short server_port) {
    stdext::info("Connecting to the server...");

    auto client = Debug::TransportClient(server_host, server_port);

    stdext::success("Connected to the server!");

    while (client.isConnected()) {
        auto [command, argument] = processArgument();

        if (command == "exit" || command == "quit") {
            client.sendRequest(Debug::RequestCode::Close);
            return;
        }

        if (!kRequestCommands.contains(command)) {
            stdext::error("Unknown command: '{}'.", command);
            continue;
        }

        try {
            auto request_code = kRequestCommands.at(command);
            auto request_data = Debug::TransportData();

            buildRequest(argument, request_code, request_data);

            if (!client.sendRequest(request_code, request_data)) {
                stdext::error("Failed to send command '{}' to server.", command);
                continue;
            }

            auto response_code = Debug::ResponseCode();
            auto response_data = Debug::TransportData();

            if (!client.getResponse(response_code, response_data)) {
                stdext::error("Failed to receive response for command '{}'.", command);
                continue;
            }

            if (response_code == Debug::ResponseCode::Fatal) {
                throw std::runtime_error(response_data.get_value("message"));
            }

            handleRequestResult(request_code, response_code, response_data);

            if (request_code == Debug::RequestCode::Step && response_code != Debug::ResponseCode::Error) {
                if (!client.sendRequest(Debug::RequestCode::Bytecode, Debug::TransportData())) {
                    stdext::error("Failed to request bytecode dump after step.");
                    continue;
                }

                if (!client.getResponse(response_code, response_data)) {
                    stdext::error("Failed to receive bytecode dump after step.");
                    continue;
                }

                handleRequestResult(Debug::RequestCode::Bytecode, response_code, response_data);
            }
        }
        catch (const std::exception& exception) {
            stdext::error("Failed to process command '{}': {}", command, exception.what());
        }
    }
}
