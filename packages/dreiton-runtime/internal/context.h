// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "dreiton_internals.h"
#include "dreiton_runtime.h"
#include "image/format.h"
#include "image/reader.h"
#include "instruction.h"

#include <stdext/hash_map.hpp>
#include <stdext/hash_set.hpp>
#include <stdext/memory.hpp>

#include <cstdint>

#define CONTEXT_WINDOW_MIN 1
#define DEFAULT_OUTPUT_REG 0

using Breakpoints = stdext::hash_set<Instruction*>;
using KnownFunctions = stdext::hash_set<DreitonFunction*>;
using NativeFunctions = stdext::hash_map<std::string, DreitonFunc>;

using ImageView = stdext::memory_view<Image::ImageView>;
using FunctionView = stdext::memory_view<ImageFunction>;
using ConstantView = stdext::memory_view<const char>;

enum class ContextError {
    Exception,
    Critical
};

struct CallFrame {
    uint32_t window_base;
    Instruction* program_counter;
    Instruction* program_end;
    Instruction* safe_point;
    ImageFunction* function_view;
    Image::ImageView* module_image;
};

struct ContextMemory {
    uint32_t current_frame;
    uint32_t window_base;
    uint32_t window_top;
    CallFrame* call_stack;
    DreitonValue return_value;
    DreitonValue* register_stack;
};

struct ContextDebug {
#ifdef DREITON_INSPECT_BUILD
    bool step_limit_enabled;
    uint32_t steps_remaining;
    Instruction* allowed_instruction;
    Breakpoints breakpoints;
#endif
};

struct ContextConfig {
    void* shared_pointer;
    uint32_t frame_capacity;
    uint32_t register_capacity;
    KnownFunctions known_functions;
    NativeFunctions native_functions;
};

typedef struct DreitonContext {
    DreitonStatus status;
    DreitonError error;
    ContextDebug debug;
    ContextConfig config;
    ContextMemory memory;
} DreitonContext;

inline auto GetCurrentFrameIndex(DreitonContext* context) {
    return context->memory.current_frame - 1;
}

inline auto& GetCurrentFrame(DreitonContext* context) {
    return context->memory.call_stack[context->memory.current_frame - 1];
}

inline auto& GetCurrentFrame(ContextMemory& memory) {
    return memory.call_stack[memory.current_frame - 1];
}

inline auto* GetCurrentWindow(CallFrame& frame, ContextMemory& memory) {
    return memory.register_stack + frame.window_base;
}

inline auto* GetCurrentWindow(ContextMemory& memory) {
    return GetCurrentWindow(GetCurrentFrame(memory), memory);
}

inline auto* GetCurrentWindow(DreitonContext* context) {
    return GetCurrentWindow(context->memory);
}

inline void SaveOutputRegister(DreitonContext* context, DreitonValue* registers) {
    context->memory.return_value = registers[DEFAULT_OUTPUT_REG];
}

inline void LoadOutputRegister(DreitonContext* context, DreitonValue* registers) {
    registers[DEFAULT_OUTPUT_REG] = context->memory.return_value;
}
