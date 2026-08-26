#pragma once

#include "dreiton_md.h"
#include "dreiton_runtime.h"

#include <stdbool.h>
#include <stdint.h>

#define DREITON_LIBRARY_MAIN "dreiton_main"

#ifdef __cplusplus
#define DREITON_MAIN extern "C" DREITON_EXPORT
#else
#define DREITON_MAIN DREITON_EXPORT
#endif

typedef enum DreitonStatus {
    DREITON_OK,
    DREITON_SUSPENDED,
    DREITON_BREAKPOINT,
    DREITON_ERROR,
    DREITON_FATAL
} DreitonStatus;

typedef enum DreitonError {
    DREITON_NONE_ERROR,
    DREITON_UNKNOWN_ERROR,
    DREITON_INTERNAL_ERROR,
    DREITON_UNRESOLVED_ERROR,
    DREITON_RUNTIME_ERROR,
    DREITON_FUNCTION_ERROR,
    DREITON_BYTECODE_ERROR,
    DREITON_ARITHMETIC_ERROR,
    DREITON_STACK_UNDERFLOW_ERROR,
    DREITON_STACK_OVERFLOW_ERROR
} DreitonError;

typedef union DreitonValue {
    int32_t ivalue;
    int64_t lvalue;
    float fvalue;
    double dvalue;
} DreitonValue;

#ifdef __cplusplus
extern "C" {
#endif

/// Debug functions

DREITON_API void Dreiton_SetStepLimit(DreitonContext* context, int steps);
DREITON_API void Dreiton_ClearStepLimit(DreitonContext* context);
DREITON_API int Dreiton_GetStepCount(DreitonContext* context);

DREITON_API void* Dreiton_GetProgramCounter(DreitonContext* context);
DREITON_API uint32_t Dreiton_GetProgramOffset(DreitonContext* context, DreitonModule* module);

DREITON_API bool Dreiton_SetBreakpoint(DreitonContext* context, DreitonModule* module, uint32_t offset);
DREITON_API bool Dreiton_RemoveBreakpoint(DreitonContext* context, DreitonModule* module, uint32_t offset);
DREITON_API void Dreiton_AllowInstruction(DreitonContext* context);

/// Context control Functions

DREITON_API void Dreiton_SetSharedPointer(DreitonContext* ctx, void* ptr);
DREITON_API void* Dreiton_GetSharedPointer(DreitonContext* ctx);

DREITON_API DreitonStatus Dreiton_GetStatusCode(DreitonContext* context);
DREITON_API DreitonError Dreiton_GetErrorCode(DreitonContext* context);

DREITON_API void Dreiton_SetStatusCode(DreitonContext* context, DreitonStatus code);
DREITON_API void Dreiton_ResetStatus(DreitonContext* context);

DREITON_API void Dreiton_RaiseError(DreitonContext* context, DreitonError code);
DREITON_API void Dreiton_RaiseFatalError(DreitonContext* context, DreitonError code);
DREITON_API void Dreiton_RaiseRuntimeError(DreitonContext* context, DreitonValue value);

DREITON_API const char* Dreiton_GetStatusMessage(DreitonStatus status);
DREITON_API const char* Dreiton_GetErrorMessage(DreitonError error);

DREITON_API void Dreiton_PrintStackTrace(DreitonContext* context, DreitonModule* module);
DREITON_API void Dreiton_PrintStopReason(DreitonContext* context, DreitonModule* module);

/// Context result handler functions

DREITON_API DreitonValue Dreiton_GetResult(DreitonContext* context);
DREITON_API void Dreiton_SetResult(DreitonContext* context, DreitonValue value);

/// Call stack functions

DREITON_API bool Dreiton_CreateFrame(DreitonContext* context, DreitonModule* module, DreitonFunction* func_ptr);
DREITON_API bool Dreiton_RemoveFrame(DreitonContext* context);

DREITON_API int Dreiton_GetFrameCount(DreitonContext* context);
DREITON_API int Dreiton_GetCurrentFrame(DreitonContext* context);

DREITON_API DreitonFunction* Dreiton_GetFrameFunction(DreitonContext* context, int index);
DREITON_API DreitonValue* Dreiton_GetRegisters(DreitonContext* context, int index);
DREITON_API int Dreiton_GetRegisterCount(DreitonContext* context, int index);

/// Register Stack functions

DREITON_API int Dreiton_GetRegisterStackSize(DreitonContext* context);
DREITON_API DreitonValue* Dreiton_GetRegisterStack(DreitonContext* context);

DREITON_API bool Dreiton_IsEmpty(DreitonContext* context);
DREITON_API bool Dreiton_IsFull(DreitonContext* context);

DREITON_API void Dreiton_PushValue(DreitonContext* context, DreitonValue value);
DREITON_API void Dreiton_PushI32(DreitonContext* context, int32_t value);
DREITON_API void Dreiton_PushI64(DreitonContext* context, int64_t value);
DREITON_API void Dreiton_PushF32(DreitonContext* context, float value);
DREITON_API void Dreiton_PushF64(DreitonContext* context, double value);

DREITON_API DreitonValue Dreiton_PopValue(DreitonContext* context);
DREITON_API int32_t Dreiton_PopI32(DreitonContext* context);
DREITON_API int64_t Dreiton_PopI64(DreitonContext* context);
DREITON_API float Dreiton_PopF32(DreitonContext* context);
DREITON_API double Dreiton_PopF64(DreitonContext* context);

DREITON_API const char* Dreiton_PopData(DreitonContext* context, DreitonModule* module);

#ifdef __cplusplus
}
#endif
