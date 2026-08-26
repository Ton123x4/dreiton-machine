// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "dreiton_md.h"

#include <cstdint>
#include <stdbool.h>
#include <stdint.h>

typedef struct DreitonContext DreitonContext;
typedef struct DreitonFunction DreitonFunction;

/// Register identifiers

typedef enum DreitonType {
    DREITON_BUILDER_INT,
    DREITON_BUILDER_LONG,
    DREITON_BUILDER_FLOAT,
    DREITON_BUILDER_DOUBLE
} DreitonType;

#ifdef __cplusplus
extern "C" {
#endif

/// Context

DREITON_API DreitonContext* DreitonBuilder_CreateContext(const char* name);

DREITON_API void DreitonBuilder_DisposeContext(DreitonContext* ctx);

DREITON_API void DreitonBuilder_DebugInformation(DreitonContext* ctx, bool value);

DREITON_API const char* DreitonBuilder_GetErrorMessage(DreitonContext* ctx);

DREITON_API bool DreitonBuilder_EmitAssembly(DreitonContext* ctx, const char* path);

DREITON_API bool DreitonBuilder_EmitModule(DreitonContext* ctx, const char* path);

/// Constants declarations

DREITON_API int DreitonBuilder_CreateInteger(DreitonContext* ctx, const char* name, int32_t value);

DREITON_API int DreitonBuilder_CreateLong(DreitonContext* ctx, const char* name, int64_t value);

DREITON_API int DreitonBuilder_CreateFloat(DreitonContext* ctx, const char* name, float value);

DREITON_API int DreitonBuilder_CreateDouble(DreitonContext* ctx, const char* name, double value);

DREITON_API int DreitonBuilder_CreateBytes(DreitonContext* ctx, const char* name, char* data, int size);

/// Function declarations

DREITON_API DreitonFunction* DreitonBuilder_CreateFunction(DreitonContext* ctx, const char* name);

DREITON_API int DreitonBuilder_CreateReference(DreitonContext* ctx, const char* name);

DREITON_API int DreitonBuilder_CreateLabel(DreitonFunction* func, const char* name);

DREITON_API void DreitonBuilder_BindLabel(DreitonFunction* func, int label_id);

void DreitonBuilder_SourceMark(DreitonFunction* func, const char* name, int line);

/// Local variable declaration

DREITON_API int DreitonBuilder_CreateLocal(DreitonFunction* func, const char* name);

/// Register access

DREITON_API void DreitonBuilder_Load(DreitonFunction* func, uint8_t target);

DREITON_API void DreitonBuilder_Store(DreitonFunction* func, uint8_t target);

DREITON_API void DreitonBuilder_LoadValue(DreitonFunction* func, int value);

DREITON_API void DreitonBuilder_LoadConstant(DreitonFunction* func, int constant_id);

DREITON_API void DreitonBuilder_LoadImmediate(DreitonFunction* func, uint8_t target, uint16_t value);

DREITON_API void DreitonBuilder_MoveRegisters(DreitonFunction* func, uint8_t target, uint8_t source);

DREITON_API void DreitonBuilder_ExchangeRegisters(DreitonFunction* func, uint8_t left, uint8_t right);

/// Guard System

DREITON_API void DreitonBuilder_Save(DreitonFunction* func);

DREITON_API void DreitonBuilder_Drop(DreitonFunction* func);

/// Function Arguments

DREITON_API void DreitonBuilder_SendImmediate(DreitonFunction* func, int value);

DREITON_API void DreitonBuilder_SendConstant(DreitonFunction* func, int constant_id);

DREITON_API void DreitonBuilder_SendFunction(DreitonFunction* func, DreitonFunction* value);

DREITON_API void DreitonBuilder_SendRegister(DreitonFunction* func, uint8_t target);

/// Core flow control

DREITON_API void DreitonBuilder_Return(DreitonFunction* func);

DREITON_API void DreitonBuilder_Break(DreitonFunction* func);

DREITON_API void DreitonBuilder_Raise(DreitonFunction* func);

DREITON_API void DreitonBuilder_NoOperation(DreitonFunction* func);

/// Append interfaces

DREITON_API void DreitonBuilder_CallReference(DreitonFunction* func, int ref_index);

DREITON_API void DreitonBuilder_CallFunction(DreitonFunction* func, DreitonFunction* label);

/// Branch Instructions

DREITON_API void DreitonBuilder_Branch(DreitonFunction* func, int label_id);

DREITON_API void DreitonBuilder_BranchIfEqual(DreitonFunction* func, int label_id);

DREITON_API void DreitonBuilder_BranchIfNotEqual(DreitonFunction* func, int label_id);

DREITON_API void DreitonBuilder_BranchIfLessThan(DreitonFunction* func, int label_id);

DREITON_API void DreitonBuilder_BranchIfLessOrEqual(DreitonFunction* func, int label_id);

DREITON_API void DreitonBuilder_BranchIfGreaterThan(DreitonFunction* func, int label_id);

DREITON_API void DreitonBuilder_BranchIfGreaterOrEqual(DreitonFunction* func, int label_id);

/// Cast Instructions

DREITON_API void DreitonBuilder_Cast(DreitonFunction* func, DreitonType from_type, DreitonType to_type, uint8_t target, uint8_t source);

/// Comparison Instructions

DREITON_API void DreitonBuilder_Compare(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_IsEqual(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source);

DREITON_API void DreitonBuilder_NotEqual(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source);

DREITON_API void DreitonBuilder_LessThan(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source);

DREITON_API void DreitonBuilder_LessOrEqual(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source);

DREITON_API void DreitonBuilder_GreaterThan(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source);

DREITON_API void DreitonBuilder_GreaterOrEqual(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source);

/// Logic Instructions

DREITON_API void DreitonBuilder_And(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_Or(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_Xor(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_Not(DreitonFunction* func, DreitonType type, uint8_t target, int source);

DREITON_API void DreitonBuilder_ShiftLeft(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_ShiftRight(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_ShiftArithmeticRight(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_SwapBytes(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source);

/// Arithmetic Instructions

DREITON_API void DreitonBuilder_Add(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_Sub(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_Mul(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_Div(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);

DREITON_API void DreitonBuilder_Rem(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right);


#ifdef __cplusplus
}
#endif
