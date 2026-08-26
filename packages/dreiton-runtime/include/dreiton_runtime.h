#pragma once

#include "dreiton_md.h"
#include <stdbool.h>
#include <stdint.h>

#define DREITON_INVALID -1

typedef union DreitonValue DreitonValue;
typedef struct DreitonContext DreitonContext;

typedef void DreitonModule;
typedef void DreitonFunction;
typedef int (*DreitonFunc)(DreitonContext*, DreitonModule*);

#ifdef __cplusplus
extern "C" {
#endif

/// Context Functions

DREITON_API DreitonContext* Dreiton_CreateContext();
DREITON_API DreitonContext* Dreiton_CloneContext(DreitonContext* context);
DREITON_API void Dreiton_ReleaseContext(DreitonContext* context);

DREITON_API bool Dreiton_InitCallStack(DreitonContext* context, uint32_t size);
DREITON_API bool Dreiton_InitRegisterStack(DreitonContext* context, uint32_t size);

DREITON_API bool Dreiton_IsInitialized(DreitonContext* context);
DREITON_API bool Dreiton_IsRunning(DreitonContext* context);
DREITON_API bool Dreiton_IsSuccess(DreitonContext* context);
DREITON_API bool Dreiton_IsBreakpoint(DreitonContext* context);

DREITON_API void Dreiton_RegisterFunction(DreitonContext* context, const char* name, DreitonFunc handler);

/// Loader Functions

DREITON_API DreitonModule* Dreiton_LoadModule(const char* filename);
DREITON_API DreitonModule* Dreiton_CreateModule(char* bytes, int size);
DREITON_API void Dreiton_ReleaseModule(DreitonModule* module);

DREITON_API DreitonFunction* Dreiton_GetFunctionAt(DreitonModule* module, int index);
DREITON_API DreitonFunction* Dreiton_GetFunction(DreitonModule* module, const char* name);
DREITON_API DreitonFunction* Dreiton_GetLocalFunction(DreitonModule* module, const char* name);
DREITON_API DreitonFunction* Dreiton_GetExternalFunction(DreitonModule* module, const char* name);

DREITON_API uint32_t Dreiton_GetFunctionOffset(DreitonFunction* func_ptr);
DREITON_API uint32_t Dreiton_GetSourceOffset(DreitonModule* module, const char* name, int line);

DREITON_API const char* Dreiton_GetConstantData(DreitonModule* module, int index);
DREITON_API const char* Dreiton_GetFunctionName(DreitonModule* module, DreitonFunction* func_ptr);

/// Interpreter Functions

DREITON_API bool Dreiton_InvokeNative(DreitonContext* context, DreitonModule* module, const char* name);
DREITON_API bool Dreiton_InvokeVirtual(DreitonContext* context, DreitonModule* module, DreitonFunction* func_ptr);
DREITON_API bool Dreiton_InvokeFunction(DreitonContext* context, DreitonModule* module, DreitonFunction* func_ptr);

DREITON_API bool Dreiton_Execute(DreitonContext* context, DreitonModule* module);
DREITON_API bool Dreiton_Interpreter(DreitonContext* context, DreitonModule* module);

#ifdef __cplusplus
}
#endif
