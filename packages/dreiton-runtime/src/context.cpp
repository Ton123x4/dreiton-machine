#define DREITON_IMPLEMENT

#include "context.h"

#include "dreiton_internals.h"
#include "dreiton_runtime.h"

#include <stdext/filesystem.hpp>
#include <stdext/fstream.hpp>
#include <stdext/library.hpp>
#include <stdext_endian.h>
#include <stdext_sys.h>

#include <cstring>

DreitonContext* Dreiton_CreateContext() {
    auto context = new DreitonContext();

    #ifdef DREITON_INSPECT_BUILD
    context->debug.allowed_instruction = nullptr;
    context->debug.step_limit_enabled = false;
    context->debug.steps_remaining = 0;
    #endif

    context->config.shared_pointer = nullptr;
    context->config.frame_capacity = 0;
    context->config.register_capacity = 0;

    context->memory.current_frame = 0;
    context->memory.window_base = 0;
    context->memory.window_top = CONTEXT_WINDOW_MIN;

    context->memory.call_stack = nullptr;
    context->memory.register_stack = nullptr;

    Dreiton_ResetStatus(context);

    return context;
}

DreitonContext* Dreiton_CloneContext(DreitonContext* context) {
    return nullptr;
}

void Dreiton_ReleaseContext(DreitonContext* context) {
    if (context->memory.call_stack) {
        delete[] context->memory.call_stack;
    }

    if (context->memory.register_stack) {
        delete[] context->memory.register_stack;
    }

    delete context;
}

bool Dreiton_InitCallStack(DreitonContext* context, uint32_t size) {
    if (context->config.frame_capacity > 0) {
        return false;
    }

    context->memory.call_stack = new CallFrame[size];
    context->config.frame_capacity = size;

    return context->memory.call_stack != nullptr;
}

bool Dreiton_InitRegisterStack(DreitonContext* context, uint32_t size) {
    if (context->config.register_capacity > 0) {
        return false;
    }

    context->memory.register_stack = new DreitonValue[size];
    context->config.register_capacity = size;

    if (context->memory.register_stack) {
        memset(context->memory.register_stack, 0, size * sizeof(DreitonValue));
    }

    return context->memory.register_stack != nullptr;
}

bool Dreiton_IsInitialized(DreitonContext* context) {
    return context->memory.call_stack != nullptr && context->memory.register_stack != nullptr;
}

bool Dreiton_IsRunning(DreitonContext* context) {
    return context->memory.current_frame > 0;
}

bool Dreiton_IsSuccess(DreitonContext* context) {
    return context->status == DREITON_OK;
}

bool Dreiton_IsBreakpoint(DreitonContext* context) {
    return context->status == DREITON_BREAKPOINT;
}

void Dreiton_RegisterFunction(DreitonContext* context, const char* name, DreitonFunc handler) {
    context->config.native_functions.insert(name, handler);
}
