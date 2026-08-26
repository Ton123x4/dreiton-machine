#include "debug_server.h"

#include "ddebug/debug.h"
#include "decoder/decoder.h"
#include "dreiton_internals.h"
#include "dreiton_runtime.h"
#include "image/reader.h"
#include "instruction.h"
#include "stdext/forge.hpp"

#include <stdext/hash_map.hpp>
#include <stdext/logger.hpp>
#include <stdext/string.hpp>

#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>

using BreakpointTable = stdext::hash_map<std::string, int32_t>;

static auto kServerMessage = stdext::hash_map<DreitonStatus, const char*>{
    { DREITON_OK, "Execution finished." },
    { DREITON_SUSPENDED, "Execution was suspended." },
    { DREITON_BREAKPOINT, "The program reached a breakpoint." },
    { DREITON_ERROR, "A runtime exception was raised." },
    { DREITON_FATAL, "A fatal error was raised." },
};

static auto kServerCode = stdext::hash_map<DreitonStatus, Debug::ResponseCode>{
    { DREITON_OK, Debug::ResponseCode::Success },
    { DREITON_SUSPENDED, Debug::ResponseCode::Warn },
    { DREITON_BREAKPOINT, Debug::ResponseCode::Warn },
    { DREITON_ERROR, Debug::ResponseCode::Error },
    { DREITON_FATAL, Debug::ResponseCode::Error },
};

static void getCallStack(DreitonContext* context, DreitonModule* module, Debug::TransportData& response) {
    auto frame_count = Dreiton_GetFrameCount(context);

    for (int index = 0; index < frame_count; index++) {
        auto function_ref = Dreiton_GetFrameFunction(context, index);
        auto function_name = Dreiton_GetFunctionName(module, function_ref);

        response.append("call_stack", function_name);
    }
}

static void getContextStatus(DreitonContext* context, Debug::TransportData& response) {
    auto status_code = Dreiton_GetStatusCode(context);
    auto error_code = Dreiton_GetErrorCode(context);

    response.insert("status_code", std::format("{}", static_cast<int>(status_code)));
    response.insert("error_code", std::format("{}", static_cast<int>(error_code)));

    response.insert("status_message", Dreiton_GetStatusMessage(status_code));
    response.insert("error_message", Dreiton_GetErrorMessage(error_code));
}

static void handleStatus(Debug::TransportServer& server, DreitonContext* context) {
    auto response = Debug::TransportData();

    getContextStatus(context, response);

    server.sendResponse(Debug::ResponseCode::Success, response);
}

static void handleTrace(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module) {
    auto response = Debug::TransportData();

    getCallStack(context, module, response);

    server.sendResponse(Debug::ResponseCode::Success, response);
}

static void handleLocals(Debug::TransportServer& server, DreitonContext* context) {
    auto current_frame = Dreiton_GetCurrentFrame(context);
    auto register_stack = Dreiton_GetRegisters(context, current_frame);
    auto register_count = Dreiton_GetRegisterCount(context, current_frame);
    auto response = Debug::TransportData();

    for (int index = 0; index < register_count; index++) {
        response.append("locals", std::format("0x{:02X}", register_stack[index].lvalue));
    }

    server.sendResponse(Debug::ResponseCode::Success, response);
}

static void handleBytecode(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module) {
    auto program_counter = Dreiton_GetProgramCounter(context);
    auto program_offset = Dreiton_GetProgramOffset(context, module);

    if (program_counter == nullptr) {
        throw std::runtime_error("No active frame: call stack is empty.");
    }

    auto image_view = reinterpret_cast<Image::ImageView*>(module);
    auto instruction = reinterpret_cast<const Instruction*>(program_counter);
    auto response = Debug::TransportData();

    response.insert("offset", std::format("0x{:08X}", program_offset));
    response.insert("instruction", Decoder::DecodeInstruction(image_view, instruction));

    server.sendResponse(Debug::ResponseCode::Success, response);
}

static void handleExecute(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module) {
    if (Dreiton_Execute(context, module)) {
        server.sendResponse(Debug::ResponseCode::Success, "Execution finishied");
        return;
    }

    auto response = Debug::TransportData();
    auto status_code = Dreiton_GetStatusCode(context);
    auto server_code = kServerCode.at(status_code);

    getContextStatus(context, response);
    getCallStack(context, module, response);

    server.sendResponse(server_code, response);
}

static void handleContinue(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module) {
    if (!Dreiton_IsRunning(context)) {
        throw std::runtime_error("Program is not running.");
    }

    Dreiton_AllowInstruction(context);
    Dreiton_ResetStatus(context);
    handleExecute(server, context, module);
}

static void handleStep(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module, const Debug::TransportData& request_data) {
    if (!Dreiton_IsRunning(context)) {
        throw std::runtime_error("Program is not running.");
    }

    auto steps = 1;

    if (request_data.contains("steps")) {
        size_t parsed_chars = 0;
        auto steps_text = request_data.get_value("steps");

        steps = std::stoi(steps_text, &parsed_chars);

        if (parsed_chars != steps_text.size() || steps <= 0) {
            throw std::runtime_error("'steps' must be a positive integer.");
        }
    }

    Dreiton_AllowInstruction(context);
    Dreiton_SetStepLimit(context, steps);
    Dreiton_ResetStatus(context);

    handleExecute(server, context, module);

    Dreiton_ClearStepLimit(context);
}

static void handleStop(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module, BreakpointTable& breakpoints, const Debug::TransportData& request_data) {
    if (!request_data.contains("file") || !request_data.contains("line")) {
        throw std::runtime_error("Expected 'file' and 'line'.");
    }

    size_t parsed_chars = 0;

    auto file = request_data.get_value("file");
    auto line_text = request_data.get_value("line");
    auto line_number = std::stoi(line_text, &parsed_chars);

    if (parsed_chars != line_text.size()) {
        throw std::runtime_error("'line' must be an integer.");
    }

    auto source_offset = Dreiton_GetSourceOffset(module, file.c_str(), line_number);

    if (source_offset == DREITON_INVALID) {
        throw std::runtime_error("Source location not found.");
    }

    if (!Dreiton_SetBreakpoint(context, module, source_offset)) {
        throw std::runtime_error("Failed to set breakpoint.");
    }

    breakpoints.insert(std::format("{}:{}", file, line_number), source_offset);
    server.sendResponse(Debug::ResponseCode::Success);
}

static void handleBreak(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module, BreakpointTable& breakpoints, const Debug::TransportData& request_data) {
    if (!request_data.contains("name")) {
        throw std::runtime_error("Expected 'name'.");
    }

    auto function_name = request_data.get_value("name");
    auto selected_func = Dreiton_GetLocalFunction(module, function_name.c_str());

    if (selected_func == nullptr) {
        throw std::runtime_error("Function not found.");
    }

    auto function_offset = Dreiton_GetFunctionOffset(selected_func);

    if (request_data.contains("offset")) {
        size_t parsed_chars = 0;

        auto offset_text = request_data.get_value("offset");
        auto instruction_offset = std::stoi(offset_text, &parsed_chars);

        if (parsed_chars != offset_text.size()) {
            throw std::runtime_error("'offset' must be an integer.");
        }

        function_offset += instruction_offset * 4;
    }

    if (!Dreiton_SetBreakpoint(context, module, function_offset)) {
        throw std::runtime_error("Failed to set breakpoint.");
    }

    if (function_offset == 0) {
        breakpoints.insert(function_name, function_offset);
    }
    else {
        breakpoints.insert(std::format("{}:{}", function_name, function_offset), function_offset);
    }

    server.sendResponse(Debug::ResponseCode::Success);
}

static void handleList(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module, BreakpointTable& breakpoints) {
    auto response = Debug::TransportData();

    for (const auto& [name, offset] : breakpoints) {
        response.append("breakpoints", name);
    }

    server.sendResponse(Debug::ResponseCode::Success, response);
}

static void handleClear(Debug::TransportServer& server, DreitonContext* context, DreitonModule* module, BreakpointTable& breakpoints, const Debug::TransportData& request_data) {
    if (!request_data.contains("key")) {
        throw std::runtime_error("Expected 'key'.");
    }

    auto target = request_data.get_value("key");

    if (!breakpoints.contains(target)) {
        throw std::runtime_error("No breakpoint set for that key.");
    }

    Dreiton_RemoveBreakpoint(context, module, breakpoints.at(target));
    breakpoints.remove(target);
    server.sendResponse(Debug::ResponseCode::Success);
}

int startServer(const DebugConfig& config, DreitonContext* context, DreitonModule* module) {
    auto server = Debug::TransportServer(config.server_host, config.server_port);

    stdext::warn("Waiting for debugger connection on {}:{}...", config.server_host, config.server_port);

    while (!server.acceptConnection()) {
        stdext::error("Failed to connect to client.");
    }

    stdext::success("Debugger connected.");

    auto breakpoints = BreakpointTable();

    while (server.isConnected()) {
        auto request_code = Debug::RequestCode();
        auto request_data = Debug::TransportData();

        if (!server.getRequest(request_code, request_data)) {
            stdext::error("Failed to receive command from client.");
            continue;
        }

        stdext::debug("RequestCommand: code = {}", static_cast<int>(request_code));

        try {
            switch (request_code) {
                case Debug::RequestCode::Status:
                    handleStatus(server, context);
                    break;

                case Debug::RequestCode::Trace:
                    handleTrace(server, context, module);
                    break;

                case Debug::RequestCode::Locals:
                    handleLocals(server, context);
                    break;

                case Debug::RequestCode::Bytecode:
                    handleBytecode(server, context, module);
                    break;

                case Debug::RequestCode::Execute:
                    handleExecute(server, context, module);
                    break;

                case Debug::RequestCode::Continue:
                    handleContinue(server, context, module);
                    break;

                case Debug::RequestCode::Step:
                    handleStep(server, context, module, request_data);
                    break;

                case Debug::RequestCode::Stop:
                    handleStop(server, context, module, breakpoints, request_data);
                    break;

                case Debug::RequestCode::Break:
                    handleBreak(server, context, module, breakpoints, request_data);
                    break;

                case Debug::RequestCode::List:
                    handleList(server, context, module, breakpoints);
                    break;

                case Debug::RequestCode::Clear:
                    handleClear(server, context, module, breakpoints, request_data);
                    break;

                case Debug::RequestCode::Close:
                    return 0;

                default:
                    server.sendResponse(Debug::ResponseCode::Error, Debug::TransportData());
                    break;
            }
        }
        catch (const std::runtime_error& exception) {
            stdext::warn("Request rejected: {}", exception.what());
            server.sendResponse(Debug::ResponseCode::Fatal, exception.what());
        }
        catch (const std::exception& exception) {
            stdext::error("Unhandled exception while processing request: {}", exception.what());

            if constexpr (stdext::is_release) {
                server.sendResponse(Debug::ResponseCode::Fatal, "Internal server error.");
            }
            else {
                server.sendResponse(Debug::ResponseCode::Fatal, std::format("Internal error: {}", exception.what()));
            }
        }
    }

    return 0;
}
