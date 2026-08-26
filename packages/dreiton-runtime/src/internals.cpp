#define DREITON_IMPLEMENT

#include "context.h"
#include "dreiton_internals.h"
#include "dreiton_runtime.h"
#include "instruction.h"
#include "opcodes.h"

#include <stdext/console.hpp>
#include <stdext/forge.hpp>
#include <stdext/logger.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>

enum class SecurityLevel {
    Safe,
    Constant,
    Function,
    Immediate,
    Register,
    CBranch,
    Branch,
    Terminator
};

static const SecurityLevel kInstructions[] = {
#define OPDEF(O, N, T, S, B) [B] = SecurityLevel::S,
#include "opcodes.def"
#undef OPDEF
};

/// Debug functions

void Dreiton_SetStepLimit(DreitonContext* context, int steps) {
#ifdef DREITON_INSPECT_BUILD
    context->debug.steps_remaining = steps;
    context->debug.step_limit_enabled = true;
#endif
}

void Dreiton_ClearStepLimit(DreitonContext* context) {
#ifdef DREITON_INSPECT_BUILD
    context->debug.steps_remaining = 0;
    context->debug.step_limit_enabled = false;
#endif
}

int Dreiton_GetStepCount(DreitonContext* context) {
#ifdef DREITON_INSPECT_BUILD
    return context->debug.steps_remaining;
#endif

    return 0;
}

void* Dreiton_GetProgramCounter(DreitonContext* context) {
    if (context->memory.current_frame == 0) {
        return nullptr;
    }

    auto current_index = GetCurrentFrameIndex(context);
    auto current_frame = &context->memory.call_stack[current_index];

    return current_frame->program_counter;
}

uint32_t Dreiton_GetProgramOffset(DreitonContext* context, DreitonModule* module) {
    if (context->memory.current_frame == 0) {
        return 0;
    }

    auto image_view = ImageView::from(module);
    auto program_counter = reinterpret_cast<uintptr_t>(Dreiton_GetProgramCounter(context));
    auto function_data = reinterpret_cast<uintptr_t>(image_view->function_data);
    auto current_offset = static_cast<uint32_t>(program_counter - function_data);

    return current_offset;
}

bool Dreiton_SetBreakpoint(DreitonContext* context, DreitonModule* module, uint32_t offset) {
#ifdef DREITON_INSPECT_BUILD
    auto image_view = ImageView::reinterpret(module);

    if (offset >= image_view->header->function_data_size) {
        return false;
    }

    auto instruction = Instruction::reinterpret(image_view->function_data, offset);

    if (context->debug.breakpoints.contains(instruction)) {
        return false;
    }

    context->debug.breakpoints.insert(instruction);
    return true;
#else
    return false;
#endif
}

bool Dreiton_RemoveBreakpoint(DreitonContext* context, DreitonModule* module, uint32_t offset) {
#ifdef DREITON_INSPECT_BUILD
    auto image_view = ImageView::reinterpret(module);

    if (offset >= image_view->header->function_data_size) {
        return false;
    }

    auto instruction = Instruction::reinterpret(image_view->function_data, offset);

    if (!context->debug.breakpoints.contains(instruction)) {
        return false;
    }

    context->debug.breakpoints.remove(instruction);
    return true;
#else
    return false;
#endif
}

void Dreiton_AllowInstruction(DreitonContext* context) {
#ifdef DREITON_INSPECT_BUILD
    if (context->memory.current_frame == 0) {
        return;
    }

    auto current_index = GetCurrentFrameIndex(context);
    auto current_frame = &context->memory.call_stack[current_index];

    context->debug.allowed_instruction = current_frame->program_counter;
#endif
}

/// Context control Functions

void Dreiton_SetSharedPointer(DreitonContext* ctx, void* ptr) {
    ctx->config.shared_pointer = ptr;
}

void* Dreiton_GetSharedPointer(DreitonContext* ctx) {
    return ctx->config.shared_pointer;
}

DreitonStatus Dreiton_GetStatusCode(DreitonContext* context) {
    return context->status;
}

DreitonError Dreiton_GetErrorCode(DreitonContext* context) {
    return context->error;
}

void Dreiton_SetStatusCode(DreitonContext* context, DreitonStatus code) {
    context->status = code;
}

void Dreiton_ResetStatus(DreitonContext* context) {
    context->status = DREITON_OK;
    context->error = DREITON_NONE_ERROR;
}

void Dreiton_RaiseError(DreitonContext* context, DreitonError code) {
    context->status = DREITON_ERROR;
    context->error = code;

    if (Dreiton_IsRunning(context)) {
        throw ContextError::Exception;
    }
}

void Dreiton_RaiseFatalError(DreitonContext* context, DreitonError code) {
    context->status = DREITON_FATAL;
    context->error = code;

    if (Dreiton_IsRunning(context)) {
        throw ContextError::Critical;
    }
}

void Dreiton_RaiseRuntimeError(DreitonContext* context, DreitonValue value) {
    Dreiton_SetResult(context, value);
    Dreiton_RaiseError(context, DREITON_RUNTIME_ERROR);
}

const char* Dreiton_GetStatusMessage(DreitonStatus status) {
    switch (status) {
        case DREITON_OK:
            return "None";

        case DREITON_SUSPENDED:
            return "Suspended";

        case DREITON_BREAKPOINT:
            return "Breakpoint";

        case DREITON_ERROR:
            return "Error";

        case DREITON_FATAL:
            return "Fatal Error";
    }

    return "Unrecognized status code";
}

const char* Dreiton_GetErrorMessage(DreitonError error) {
    switch (error) {
        case DREITON_NONE_ERROR:
            return "No error";

        case DREITON_UNKNOWN_ERROR:
            return "An unknown error occurred";

        case DREITON_INTERNAL_ERROR:
            return "Internal VM error";

        case DREITON_UNRESOLVED_ERROR:
            return "Unresolved symbol or reference";

        case DREITON_RUNTIME_ERROR:
            return "Uncaught runtime error";

        case DREITON_FUNCTION_ERROR:
            return "Function not found or invalid";

        case DREITON_BYTECODE_ERROR:
            return "Malformed or invalid bytecode";

        case DREITON_ARITHMETIC_ERROR:
            return "Arithmetic error (e.g. division by zero)";

        case DREITON_STACK_UNDERFLOW_ERROR:
            return "Stack underflow";

        case DREITON_STACK_OVERFLOW_ERROR:
            return "Stack overflow";
    }

    return "Unrecognized error code";
}

void Dreiton_PrintStackTrace(DreitonContext* context, DreitonModule* module) {
    auto frame_count = Dreiton_GetFrameCount(context);

    std::printf("Stack Trace:\n");

    for (int index = 0; index < frame_count; index++) {
        auto function_ref = Dreiton_GetFrameFunction(context, index);
        auto function_name = Dreiton_GetFunctionName(module, function_ref);

        std::printf("  [%d] %s\n", index, function_name);
    }

    std::printf("\n");
}

void Dreiton_PrintStopReason(DreitonContext* context, DreitonModule* module) {
    auto status_code = static_cast<int>(context->status);
    auto error_code = static_cast<int>(context->error);

    stdext::set_fg_color(stdout, stdext::ansi_color::red);

    std::printf("Stop Reason:\n");
    std::printf("  [%d] %s\n", status_code, Dreiton_GetStatusMessage(context->status));
    std::printf("  [%d] %s\n", error_code, Dreiton_GetErrorMessage(context->error));
    std::printf("\n");

    Dreiton_PrintStackTrace(context, module);

    stdext::reset_attr(stdout);
}

/// Context result handler functions

DreitonValue Dreiton_GetResult(DreitonContext* context) {
    return context->memory.return_value;
}

void Dreiton_SetResult(DreitonContext* context, DreitonValue value) {
    context->memory.return_value = value;
}

/// Call stack functions

inline bool checkCurrentFrame(DreitonContext* context, DreitonModule* module) {
    auto* image_view = ImageView::reinterpret(module);
    auto& current_frame = GetCurrentFrame(context);

    if (context->config.known_functions.contains(current_frame.function_view)) [[likely]] {
        return true;
    }

    auto program_counter = current_frame.program_counter;

    auto window_base = current_frame.window_base;
    auto window_size = window_base + current_frame.function_view->locals + CONTEXT_WINDOW_MIN;

    if constexpr (stdext::is_debug) {
        auto func_name = &image_view->symbol_data[current_frame.function_view->name];
        auto func_locals = current_frame.function_view->locals;

        stdext::debug("checkCurrentFrame: name={} locals={} window_base={} window_size={}", func_name, func_locals, window_base, window_size);
    }

    while (program_counter < current_frame.program_end) {
        auto instruction = program_counter++;

        if (instruction->opcode > OP_DTOF) [[unlikely]] {
            return false;
        }

        auto sec_level = kInstructions[instruction->opcode];

        if (program_counter == current_frame.program_end) [[unlikely]] {
            if (sec_level < SecurityLevel::Branch) {
                return false;
            }
        }

        switch (sec_level) {
            case SecurityLevel::Branch:
            case SecurityLevel::CBranch:
            {
                if (instruction->value >= current_frame.function_view->size) [[unlikely]] {
                    return false;
                }

                break;
            }

            case SecurityLevel::Constant:
            {
                if (instruction->value >= image_view->header->constant_table_count) [[unlikely]] {
                    return false;
                }

                break;
            }

            case SecurityLevel::Function:
            {
                if (instruction->value >= image_view->header->function_table_count) [[unlikely]] {
                    return false;
                }

                break;
            }

            case SecurityLevel::Immediate:
            {
                if (window_base + instruction->target > window_size) [[unlikely]] {
                    return false;
                }

                break;
            }

            case SecurityLevel::Register:
            {
                if (window_base + instruction->target > window_size) [[unlikely]] {
                    return false;
                }

                if (window_base + instruction->left > window_size) [[unlikely]] {
                    return false;
                }

                if (window_base + instruction->right > window_size) [[unlikely]] {
                    return false;
                }

                break;
            }

            default:
            {
                break;
            }
        }
    }

    context->config.known_functions.insert(current_frame.function_view);
    return true;
}

bool Dreiton_CreateFrame(DreitonContext* context, DreitonModule* module, DreitonFunction* func_ptr) {
    auto image_view = ImageView::reinterpret(module);

    if (context->memory.current_frame >= context->config.frame_capacity) [[unlikely]] {
        Dreiton_RaiseFatalError(context, DREITON_STACK_OVERFLOW_ERROR);
        return false;
    }

    auto function_view = FunctionView::reinterpret(func_ptr);
    auto function_frame = &context->memory.call_stack[context->memory.current_frame++];
    auto program_counter = Instruction::reinterpret(image_view->function_data, function_view->offset);
    auto program_end = Instruction::reinterpret(program_counter, function_view->size);

    function_frame->window_base = context->memory.window_base;
    function_frame->module_image = image_view;
    function_frame->function_view = function_view;
    function_frame->program_counter = program_counter;
    function_frame->program_end = program_end;
    function_frame->safe_point = nullptr;

    if (!checkCurrentFrame(context, module)) [[unlikely]] {
        context->memory.current_frame--;
        Dreiton_RaiseFatalError(context, DREITON_FUNCTION_ERROR);
        return false;
    }

    context->memory.window_base += CONTEXT_WINDOW_MIN + function_view->locals;
    context->memory.window_top = CONTEXT_WINDOW_MIN + context->memory.window_base;

    return true;
}

bool Dreiton_RemoveFrame(DreitonContext* context) {
    if (!Dreiton_IsRunning(context)) [[unlikely]] {
        Dreiton_RaiseFatalError(context, DREITON_STACK_UNDERFLOW_ERROR);
        return false;
    }

    auto& current_frame = GetCurrentFrame(context);
    auto window_size = context->memory.window_top - current_frame.window_base;

    SaveOutputRegister(context, GetCurrentWindow(context));

    memset(&context->memory.register_stack[current_frame.window_base], 0, window_size * sizeof(DreitonValue));

    context->memory.window_base = current_frame.window_base;
    context->memory.window_top = CONTEXT_WINDOW_MIN + current_frame.window_base;
    context->memory.current_frame--;

    if (context->memory.current_frame > 0) {
        LoadOutputRegister(context, GetCurrentWindow(context));
    }

    return true;
}

int Dreiton_GetFrameCount(DreitonContext* context) {
    return context->memory.current_frame;
}

int Dreiton_GetCurrentFrame(DreitonContext* context) {
    return GetCurrentFrameIndex(context);
}

DreitonFunction* Dreiton_GetFrameFunction(DreitonContext* context, int index) {
    if (index >= context->memory.current_frame) [[unlikely]] {
        return nullptr;
    }

    return context->memory.call_stack[index].function_view;
}

DreitonValue* Dreiton_GetRegisters(DreitonContext* context, int index) {
    if (index >= context->memory.current_frame) [[unlikely]] {
        return nullptr;
    }

    auto function_frame = &context->memory.call_stack[index];
    auto current_window = &context->memory.register_stack[function_frame->window_base];

    return current_window;
}

int Dreiton_GetRegisterCount(DreitonContext* context, int index) {
    if (index >= context->memory.current_frame) [[unlikely]] {
        return 0;
    }

    auto function_frame = &context->memory.call_stack[index];
    auto register_count = function_frame->window_base + function_frame->function_view->locals;

    return register_count;
}

/// Register Stack functions

int Dreiton_GetRegisterStackSize(DreitonContext* context) {
    return context->memory.window_top - CONTEXT_WINDOW_MIN;
}

DreitonValue* Dreiton_GetRegisterStack(DreitonContext* context) {
    return context->memory.register_stack;
}

bool Dreiton_IsEmpty(DreitonContext* context) {
    return context->memory.window_top == CONTEXT_WINDOW_MIN || context->memory.window_top == context->memory.window_base;
}

bool Dreiton_IsFull(DreitonContext* context) {
    return Dreiton_GetRegisterStackSize(context) >= context->config.register_capacity;
}

void Dreiton_PushValue(DreitonContext* context, DreitonValue value) {
    if (Dreiton_IsFull(context)) [[unlikely]] {
        Dreiton_RaiseFatalError(context, DREITON_STACK_OVERFLOW_ERROR);
        return;
    }

    context->memory.register_stack[context->memory.window_top++] = value;
}

void Dreiton_PushI32(DreitonContext* context, int32_t value) {
    Dreiton_PushValue(context, { .ivalue = value });
}

void Dreiton_PushI64(DreitonContext* context, int64_t value) {
    Dreiton_PushValue(context, { .lvalue = value });
}

void Dreiton_PushF32(DreitonContext* context, float value) {
    Dreiton_PushValue(context, { .fvalue = value });
}

void Dreiton_PushF64(DreitonContext* context, double value) {
    Dreiton_PushValue(context, { .dvalue = value });
}

DreitonValue Dreiton_PopValue(DreitonContext* context) {
    if (Dreiton_IsEmpty(context)) [[unlikely]] {
        Dreiton_RaiseFatalError(context, DREITON_STACK_UNDERFLOW_ERROR);
        return DreitonValue(0);
    }

    return context->memory.register_stack[--context->memory.window_top];
}

int32_t Dreiton_PopI32(DreitonContext* context) {
    return Dreiton_PopValue(context).ivalue;
}

int64_t Dreiton_PopI64(DreitonContext* context) {
    return Dreiton_PopValue(context).lvalue;
}

float Dreiton_PopF32(DreitonContext* context) {
    return Dreiton_PopValue(context).fvalue;
}

double Dreiton_PopF64(DreitonContext* context) {
    return Dreiton_PopValue(context).dvalue;
}

const char* Dreiton_PopData(DreitonContext* context, DreitonModule* module) {
    auto constant_idx = Dreiton_PopI32(context);
    auto constant_data = Dreiton_GetConstantData(module, constant_idx);

    if (constant_data == nullptr) {
        Dreiton_RaiseFatalError(context, DREITON_UNRESOLVED_ERROR);
    }

    return constant_data;
}
