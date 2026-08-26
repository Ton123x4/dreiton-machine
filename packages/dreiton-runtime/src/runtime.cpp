#define DREITON_IMPLEMENT

#include "context.h"
#include "dreiton_internals.h"
#include "dreiton_runtime.h"
#include "image/format.h"
#include "image/reader.h"
#include "instruction.h"

#include "opcodes.h"

#include <stdext/console.hpp>
#include <stdext_endian.h>
#include <stdext_handler.h>

#include <cmath>

#ifdef DREITON_INSPECT_BUILD
#define USE_COMPUTED_GOTO 0
#else
#ifdef DEBUG
#define USE_COMPUTED_GOTO 0
#else
#if defined(__GNUC__) || defined(__clang__)
#define USE_COMPUTED_GOTO 1
#else
#define USE_COMPUTED_GOTO 0
#endif
#endif
#endif

inline auto createConstant(DreitonContext* context, DreitonModule* module, int index) {
    auto image_view = ImageView::reinterpret(module);

    auto constant_value = DreitonValue();
    auto constant_info = image_view->constants[index];
    auto constant_data = image_view->constant_data + constant_info.offset;

    switch (constant_info.type) {
        case ConstantType::Int:
            constant_value.ivalue = *reinterpret_cast<int32_t*>(constant_data);
            break;

        case ConstantType::Long:
            constant_value.lvalue = *reinterpret_cast<int64_t*>(constant_data);
            break;

        case ConstantType::Float:
            constant_value.fvalue = *reinterpret_cast<float*>(constant_data);
            break;

        case ConstantType::Double:
            constant_value.dvalue = *reinterpret_cast<double*>(constant_data);
            break;

        default:
            constant_value.ivalue = index;
            break;
    }

    return constant_value;
}

inline void invokeFunction(DreitonContext* context, DreitonModule* module, int index) {
    auto image_view = ImageView::reinterpret(module);
    auto func_ptr = &image_view->functions[index];

    switch (func_ptr->type) {
        case FunctionType::Local:
            Dreiton_CreateFrame(context, image_view, func_ptr);
            break;

        case FunctionType::External:
            Dreiton_InvokeNative(context, image_view, image_view->symbol_data + func_ptr->name);
            break;
    }

    LoadOutputRegister(context, GetCurrentWindow(context));
}

inline auto getLabelOffset(DreitonContext* context, DreitonModule* module, uint32_t offset) {
    auto current_frame = GetCurrentFrame(context);
    auto image_view = ImageView::reinterpret(module);
    auto func_start = Instruction::reinterpret(image_view->function_data, current_frame.function_view->offset);

    return Instruction::reinterpret(func_start, offset);
}

inline bool findSafePoint(DreitonContext* context) {
    auto current_frame = context->memory.current_frame;
    int window_pointer = 0;

    while (current_frame > 0) {
        auto frame = &context->memory.call_stack[--current_frame];

        if (frame->safe_point) {
            context->memory.window_base = window_pointer;
            context->memory.window_top = CONTEXT_WINDOW_MIN + window_pointer;
            context->memory.current_frame = current_frame + 1;
            frame->program_counter = frame->safe_point;
            return true;
        }
        else {
            window_pointer = context->memory.window_base;
        }
    }

    return false;
}

bool Dreiton_InvokeNative(DreitonContext* context, DreitonModule* module, const char* name) {
    if (context->config.native_functions.contains(name)) [[likely]] {
        return context->config.native_functions.at(name)(context, module);
    }

    Dreiton_RaiseFatalError(context, DREITON_UNRESOLVED_ERROR);
    return false;
}

bool Dreiton_InvokeVirtual(DreitonContext* context, DreitonModule* module, DreitonFunction* func_ptr) {
    if (Dreiton_CreateFrame(context, module, func_ptr)) [[likely]] {
        return Dreiton_Execute(context, module);
    }

    return false;
}

bool Dreiton_InvokeFunction(DreitonContext* context, DreitonModule* module, DreitonFunction* func_ptr) {
    auto image_view = ImageView::reinterpret(module);
    auto function_view = FunctionView::reinterpret(func_ptr);

    if (function_view->type == FunctionType::Local) [[likely]] {
        return Dreiton_InvokeVirtual(context, module, func_ptr);
    }

    return Dreiton_InvokeNative(context, module, image_view->symbol_data + function_view->name);
}

bool Dreiton_Execute(DreitonContext* context, DreitonModule* module) {
INTERPRETER:
    try {
        return Dreiton_Interpreter(context, module);
    }
    catch (const ContextError& error) {
        if (error == ContextError::Critical) {
            return false;
        }

        if (!findSafePoint(context)) {
            return false;
        }

        Dreiton_ResetStatus(context);
        goto INTERPRETER;
    }
}

bool Dreiton_Interpreter(DreitonContext* context, DreitonModule* module) {
    #include "dispatch.def"

    if (!Dreiton_IsInitialized(context) || !Dreiton_IsRunning(context)) {
        return false;
    }

    while (true) {
        Instruction* instruction;

        auto current_frame = &GetCurrentFrame(context->memory);
        auto registers = GetCurrentWindow(context->memory);

        #ifdef DREITON_INSPECT_BUILD
        if (context->debug.breakpoints.contains(current_frame->program_counter)) {
            if (context->debug.allowed_instruction != current_frame->program_counter) {
                Dreiton_SetStatusCode(context, DREITON_BREAKPOINT);
                return false;
            }

            context->debug.allowed_instruction = nullptr;
        }

        if (context->debug.step_limit_enabled) {
            if (context->debug.steps_remaining == 0) {
                return false;
            }

            context->debug.steps_remaining--;
        }
        #endif

        instruction = current_frame->program_counter;

        INT_DISPATCH(instruction->opcode) {
            // Flow-control Instructions

            INT_CASE(OP_SAVE) {
                current_frame->safe_point = current_frame->program_counter;
                INT_NEXT;
            }

            INT_CASE(OP_DROP) {
                current_frame->safe_point = nullptr;
                INT_NEXT;
            }

            INT_CASE(OP_BEQ) {
                auto register_value = registers[DEFAULT_OUTPUT_REG];

                if (register_value.ivalue == 0) {
                    current_frame->program_counter = getLabelOffset(context, module, instruction->value);
                    INT_REDIRECT;
                }

                INT_NEXT;
            }

            INT_CASE(OP_BNE) {
                auto register_value = registers[DEFAULT_OUTPUT_REG];

                if (register_value.ivalue != 0) {
                    current_frame->program_counter = getLabelOffset(context, module, instruction->value);
                    INT_REDIRECT;
                }

                INT_NEXT;
            }

            INT_CASE(OP_BLT) {
                auto register_value = registers[DEFAULT_OUTPUT_REG];

                if (register_value.ivalue < 0) {
                    current_frame->program_counter = getLabelOffset(context, module, instruction->value);
                    INT_REDIRECT;
                }

                INT_NEXT;
            }

            INT_CASE(OP_BLE) {
                auto register_value = registers[DEFAULT_OUTPUT_REG];

                if (register_value.ivalue <= 0) {
                    current_frame->program_counter = getLabelOffset(context, module, instruction->value);
                    INT_REDIRECT;
                }

                INT_NEXT;
            }

            INT_CASE(OP_BGT) {
                auto register_value = registers[DEFAULT_OUTPUT_REG];

                if (register_value.ivalue > 0) {
                    current_frame->program_counter = getLabelOffset(context, module, instruction->value);
                    INT_REDIRECT;
                }

                INT_NEXT;
            }

            INT_CASE(OP_BGE) {
                auto register_value = registers[DEFAULT_OUTPUT_REG];

                if (register_value.ivalue >= 0) {
                    current_frame->program_counter = getLabelOffset(context, module, instruction->value);
                    INT_REDIRECT;
                }

                INT_NEXT;
            }

            INT_CASE(OP_GOTO) {
                current_frame->program_counter = getLabelOffset(context, module, instruction->value);
                INT_REDIRECT;
            }

            INT_CASE(OP_CALL) {
                invokeFunction(context, module, instruction->value);
                INT_UPDATE;
            }

            INT_CASE(OP_BREAK) {
                Dreiton_SetStatusCode(context, DREITON_BREAKPOINT);
                return false;
            }

            INT_CASE(OP_RAISE) {
                Dreiton_RaiseError(context, DREITON_RUNTIME_ERROR);
            }

            INT_CASE(OP_RET) {
                Dreiton_RemoveFrame(context);

                if (context->memory.current_frame == 0) {
                    return true;
                }

                INT_UPDATE;
            }

            // Control Instructions

            INT_CASE(OP_LOAD) {
                registers[instruction->target] = registers[DEFAULT_OUTPUT_REG];
                INT_NEXT;
            }

            INT_CASE(OP_LOADV) {
                registers[DEFAULT_OUTPUT_REG].ivalue = instruction->value;
                INT_NEXT;
            }

            INT_CASE(OP_LOADK) {
                registers[DEFAULT_OUTPUT_REG] = createConstant(context, module, instruction->value);
                INT_NEXT;
            }

            INT_CASE(OP_LOADI) {
                registers[instruction->target].ivalue = instruction->source;
                INT_NEXT;
            }

            INT_CASE(OP_STORE) {
                registers[instruction->target] = registers[DEFAULT_OUTPUT_REG];
                INT_NEXT;
            }

            INT_CASE(OP_MOVE) {
                registers[instruction->left] = registers[instruction->right];
                INT_NEXT;
            }

            INT_CASE(OP_EXCH) {
                auto temp = registers[instruction->left];

                registers[instruction->left] = registers[instruction->right];
                registers[instruction->right] = temp;
                INT_NEXT;
            }

            INT_CASE(OP_SENDV) {
                Dreiton_PushI32(context, instruction->value);
                INT_NEXT;
            }

            INT_CASE(OP_SENDK) {
                Dreiton_PushValue(context, createConstant(context, module, instruction->value));
                INT_NEXT;
            }

            INT_CASE(OP_SENDR) {
                Dreiton_PushValue(context, registers[instruction->target]);
                INT_NEXT;
            }

            // Comperations Instructions

            INT_CASE(OP_ICMP) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = (left > right) - (left < right);
                INT_NEXT;
            }

            INT_CASE(OP_LCMP) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].ivalue = (left > right) - (left < right);
                INT_NEXT;
            }

            INT_CASE(OP_FCMP) {
                auto left = registers[instruction->left].fvalue;
                auto right = registers[instruction->right].fvalue;

                registers[instruction->target].ivalue = (left > right) - (left < right);
                INT_NEXT;
            }

            INT_CASE(OP_DCMP) {
                auto left = registers[instruction->left].dvalue;
                auto right = registers[instruction->right].dvalue;

                registers[instruction->target].ivalue = (left > right) - (left < right);
                INT_NEXT;
            }

            INT_CASE(OP_SEQ) {
                auto value = registers[instruction->right].ivalue;

                registers[instruction->left].ivalue = value == 0;
                INT_NEXT;
            }

            INT_CASE(OP_SNE) {
                auto value = registers[instruction->right].ivalue;

                registers[instruction->left].ivalue = value != 0;
                INT_NEXT;
            }

            INT_CASE(OP_SLT) {
                auto value = registers[instruction->right].ivalue;

                registers[instruction->left].ivalue = value < 0;
                INT_NEXT;
            }

            INT_CASE(OP_SLE) {
                auto value = registers[instruction->right].ivalue;

                registers[instruction->left].ivalue = value <= 0;
                INT_NEXT;
            }

            INT_CASE(OP_SGT) {
                auto value = registers[instruction->right].ivalue;

                registers[instruction->left].ivalue = value > 0;
                INT_NEXT;
            }

            INT_CASE(OP_SGE) {
                auto value = registers[instruction->right].ivalue;

                registers[instruction->left].ivalue = value >= 0;
                INT_NEXT;
            }

            // Bitwise Instructions

            INT_CASE(OP_IAND) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left & right;
                INT_NEXT;
            }

            INT_CASE(OP_IOR) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left | right;
                INT_NEXT;
            }

            INT_CASE(OP_IXOR) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left ^ right;
                INT_NEXT;
            }

            INT_CASE(OP_INOT) {
                auto left = registers[instruction->right].ivalue;
                registers[instruction->left].ivalue = ~left;
                INT_NEXT;
            }

            INT_CASE(OP_ISHL) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left << right;
                INT_NEXT;
            }

            INT_CASE(OP_ISHR) {
                auto left = (uint32_t)registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left >> right;
                INT_NEXT;
            }

            INT_CASE(OP_ISAR) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left >> right;
                INT_NEXT;
            }

            INT_CASE(OP_ISWAP) {
                auto left = registers[instruction->right].ivalue;

                registers[instruction->left].ivalue = STDEXT_BSWAP32(left);
                INT_NEXT;
            }

            INT_CASE(OP_LAND) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left & right;
                INT_NEXT;
            }

            INT_CASE(OP_LOR) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left | right;
                INT_NEXT;
            }

            INT_CASE(OP_LXOR) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left ^ right;
                INT_NEXT;
            }

            INT_CASE(OP_LNOT) {
                auto left = registers[instruction->right].lvalue;

                registers[instruction->left].lvalue = ~left;
                INT_NEXT;
            }

            INT_CASE(OP_LSHL) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left << right;
                INT_NEXT;
            }

            INT_CASE(OP_LSHR) {
                auto left = (uint64_t)registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left >> right;
                INT_NEXT;
            }

            INT_CASE(OP_LSAR) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left >> right;
                INT_NEXT;
            }

            INT_CASE(OP_LSWAP) {
                auto left = registers[instruction->right].lvalue;

                registers[instruction->left].lvalue = STDEXT_BSWAP64(left);
                INT_NEXT;
            }

            // Arithmetic Instructions

            INT_CASE(OP_IINC) {
                registers[instruction->left].ivalue = registers[instruction->right].ivalue + 1;
                INT_NEXT;
            }

            INT_CASE(OP_IDEC) {
                registers[instruction->left].ivalue = registers[instruction->right].ivalue - 1;
                INT_NEXT;
            }

            INT_CASE(OP_IADD) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left + right;
                INT_NEXT;
            }

            INT_CASE(OP_ISUB) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left - right;
                INT_NEXT;
            }

            INT_CASE(OP_IMUL) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                registers[instruction->target].ivalue = left * right;
                INT_NEXT;
            }

            INT_CASE(OP_IDIV) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                if (right == 0) [[unlikely]] {
                    Dreiton_RaiseError(context, DREITON_ARITHMETIC_ERROR);
                }

                registers[instruction->target].ivalue = left / right;
                INT_NEXT;
            }

            INT_CASE(OP_IREM) {
                auto left = registers[instruction->left].ivalue;
                auto right = registers[instruction->right].ivalue;

                if (right == 0) [[unlikely]] {
                    Dreiton_RaiseError(context, DREITON_ARITHMETIC_ERROR);
                }

                registers[instruction->target].ivalue = left % right;
                INT_NEXT;
            }

            INT_CASE(OP_LINC) {
                registers[instruction->left].lvalue = registers[instruction->right].lvalue + 1;
                INT_NEXT;
            }

            INT_CASE(OP_LDEC) {
                registers[instruction->left].lvalue = registers[instruction->right].lvalue - 1;
                INT_NEXT;
            }

            INT_CASE(OP_LADD) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left + right;
                INT_NEXT;
            }

            INT_CASE(OP_LSUB) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left - right;
                INT_NEXT;
            }

            INT_CASE(OP_LMUL) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                registers[instruction->target].lvalue = left * right;
                INT_NEXT;
            }

            INT_CASE(OP_LDIV) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                if (right == 0) [[unlikely]] {
                    Dreiton_RaiseError(context, DREITON_ARITHMETIC_ERROR);
                }

                registers[instruction->target].lvalue = left / right;
                INT_NEXT;
            }

            INT_CASE(OP_LREM) {
                auto left = registers[instruction->left].lvalue;
                auto right = registers[instruction->right].lvalue;

                if (right == 0) [[unlikely]] {
                    Dreiton_RaiseError(context, DREITON_ARITHMETIC_ERROR);
                }

                registers[instruction->target].lvalue = left % right;
                INT_NEXT;
            }

            INT_CASE(OP_FINC) {
                registers[instruction->left].fvalue = registers[instruction->right].fvalue + 1;
                INT_NEXT;
            }

            INT_CASE(OP_FDEC) {
                registers[instruction->left].fvalue = registers[instruction->right].fvalue - 1;
                INT_NEXT;
            }

            INT_CASE(OP_FADD) {
                auto left = registers[instruction->left].fvalue;
                auto right = registers[instruction->right].fvalue;

                registers[instruction->target].fvalue = left + right;
                INT_NEXT;
            }

            INT_CASE(OP_FSUB) {
                auto left = registers[instruction->left].fvalue;
                auto right = registers[instruction->right].fvalue;

                registers[instruction->target].fvalue = left - right;
                INT_NEXT;
            }

            INT_CASE(OP_FMUL) {
                auto left = registers[instruction->left].fvalue;
                auto right = registers[instruction->right].fvalue;

                registers[instruction->target].fvalue = left * right;
                INT_NEXT;
            }

            INT_CASE(OP_FDIV) {
                auto left = registers[instruction->left].fvalue;
                auto right = registers[instruction->right].fvalue;

                registers[instruction->target].fvalue = left / right;
                INT_NEXT;
            }

            INT_CASE(OP_FMOD) {
                auto left = registers[instruction->left].fvalue;
                auto right = registers[instruction->right].fvalue;

                registers[instruction->target].fvalue = fmodf(left, right);
                INT_NEXT;
            }

            INT_CASE(OP_DINC) {
                registers[instruction->left].dvalue = registers[instruction->right].dvalue + 1;
                INT_NEXT;
            }

            INT_CASE(OP_DDEC) {
                registers[instruction->left].dvalue = registers[instruction->right].dvalue - 1;
                INT_NEXT;
            }

            INT_CASE(OP_DADD) {
                auto left = registers[instruction->left].dvalue;
                auto right = registers[instruction->right].dvalue;

                registers[instruction->target].dvalue = left + right;
                INT_NEXT;
            }

            INT_CASE(OP_DSUB) {
                auto left = registers[instruction->left].dvalue;
                auto right = registers[instruction->right].dvalue;

                registers[instruction->target].dvalue = left - right;
                INT_NEXT;
            }

            INT_CASE(OP_DMUL) {
                auto left = registers[instruction->left].dvalue;
                auto right = registers[instruction->right].dvalue;

                registers[instruction->target].dvalue = left * right;
                INT_NEXT;
            }

            INT_CASE(OP_DDIV) {
                auto left = registers[instruction->left].dvalue;
                auto right = registers[instruction->right].dvalue;

                registers[instruction->target].dvalue = left / right;
                INT_NEXT;
            }

            INT_CASE(OP_DMOD) {
                auto left = registers[instruction->left].dvalue;
                auto right = registers[instruction->right].dvalue;

                registers[instruction->target].dvalue = fmod(left, right);
                INT_NEXT;
            }

            // Cast Instructions

            INT_CASE(OP_ITOL) {
                registers[instruction->left].lvalue = (int64_t)registers[instruction->right].ivalue;
                INT_NEXT;
            }

            INT_CASE(OP_ITOF) {
                registers[instruction->left].fvalue = (float)registers[instruction->right].ivalue;
                INT_NEXT;
            }

            INT_CASE(OP_ITOD) {
                registers[instruction->left].dvalue = (double)registers[instruction->right].ivalue;
                INT_NEXT;
            }

            INT_CASE(OP_LTOI) {
                registers[instruction->left].ivalue = (int32_t)registers[instruction->right].lvalue;
                INT_NEXT;
            }

            INT_CASE(OP_LTOF) {
                registers[instruction->left].fvalue = (float)registers[instruction->right].lvalue;
                INT_NEXT;
            }

            INT_CASE(OP_LTOD) {
                registers[instruction->left].dvalue = (double)registers[instruction->right].lvalue;
                INT_NEXT;
            }

            INT_CASE(OP_FTOI) {
                registers[instruction->left].ivalue = (int32_t)registers[instruction->right].fvalue;
                INT_NEXT;
            }

            INT_CASE(OP_FTOL) {
                registers[instruction->left].lvalue = (int64_t)registers[instruction->right].fvalue;
                INT_NEXT;
            }

            INT_CASE(OP_FTOD) {
                registers[instruction->left].dvalue = (double)registers[instruction->right].fvalue;
                INT_NEXT;
            }

            INT_CASE(OP_DTOI) {
                registers[instruction->left].ivalue = (int32_t)registers[instruction->right].dvalue;
                INT_NEXT;
            }

            INT_CASE(OP_DTOL) {
                registers[instruction->left].lvalue = (int64_t)registers[instruction->right].dvalue;
                INT_NEXT;
            }

            INT_CASE(OP_DTOF) {
                registers[instruction->left].fvalue = (float)registers[instruction->right].dvalue;
                INT_NEXT;
            }

            INT_DEFAULT() {
                Dreiton_RaiseFatalError(context, DREITON_BYTECODE_ERROR);
            }
        }
    }
}
