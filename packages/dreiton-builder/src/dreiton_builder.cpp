// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#define DREITON_IMPLEMENT

#include "dreiton_builder.h"

#include "assembler/codegen.h"
#include "assembler/nodes.h"
#include "image/writer.h"

#include "dreiton-runtime/internal/opcodes.h"

#include <stdext/fstream.hpp>
#include <stdext/hash_map.hpp>
#include <stdext/memory.hpp>

#include <deque>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#define CAST_KEY(from, to) (((int)(from) << 16) | (short)(to))

using namespace Assembler;

struct DreitonFunction {
    DreitonContext* context;
    FunctionNode::SafePtr node;
    std::vector<std::string> locals;
    std::vector<std::string> labels;

    DreitonFunction(const std::string& name, DreitonContext* context)
        : context(context), node(FunctionNode::make(name)) {
    }
};

struct DreitonContext {
    std::string module_name;
    std::string error_message;

    std::vector<SymbolNode::SafePtr> constants;
    std::vector<SymbolNode::SafePtr> references;
    std::deque<DreitonFunction> functions;

    DreitonContext(const std::string& name)
        : module_name(name) {
    }
};

static const stdext::hash_map<int, Opcode> k_castInstructions = {
    { CAST_KEY(DREITON_BUILDER_INT, DREITON_BUILDER_LONG), OP_ITOL },
    { CAST_KEY(DREITON_BUILDER_INT, DREITON_BUILDER_FLOAT), OP_ITOF },
    { CAST_KEY(DREITON_BUILDER_INT, DREITON_BUILDER_DOUBLE), OP_ITOD },

    { CAST_KEY(DREITON_BUILDER_LONG, DREITON_BUILDER_INT), OP_LTOI },
    { CAST_KEY(DREITON_BUILDER_LONG, DREITON_BUILDER_FLOAT), OP_LTOF },
    { CAST_KEY(DREITON_BUILDER_LONG, DREITON_BUILDER_DOUBLE), OP_LTOD },

    { CAST_KEY(DREITON_BUILDER_FLOAT, DREITON_BUILDER_INT), OP_FTOI },
    { CAST_KEY(DREITON_BUILDER_FLOAT, DREITON_BUILDER_LONG), OP_FTOL },
    { CAST_KEY(DREITON_BUILDER_FLOAT, DREITON_BUILDER_DOUBLE), OP_FTOD },

    { CAST_KEY(DREITON_BUILDER_DOUBLE, DREITON_BUILDER_INT), OP_DTOI },
    { CAST_KEY(DREITON_BUILDER_DOUBLE, DREITON_BUILDER_LONG), OP_DTOL },
    { CAST_KEY(DREITON_BUILDER_DOUBLE, DREITON_BUILDER_FLOAT), OP_DTOF }
};

/// Internal

inline std::string createConstantName(DreitonContext* ctx, const char* name) {
    if (name == nullptr) {
        return std::format("C_{:04X}", ctx->constants.size());
    }

    return name;
}

inline auto createConstant(DreitonContext* ctx, std::unique_ptr<SymbolNode> node) {
    int index = ctx->constants.size();

    ctx->constants.push_back(std::move(node));
    return index;
}

inline auto& getConstantName(DreitonContext* ctx, int constant_id) {
    return ctx->constants.at(constant_id)->name;
}

inline auto& getFunctionReference(DreitonContext* ctx, int symbol_id) {
    return ctx->references.at(symbol_id)->name;
}

inline auto& getFunctionReference(DreitonFunction* func) {
    return func->node->name;
}

inline auto& getLabelName(DreitonFunction* func, int label_id) {
    return func->labels.at(label_id);
}

inline void appendInstruction(DreitonFunction* func, Opcode opcode, std::unique_ptr<Operation> operation) {
    func->node->contents.push_back(InstructionContent::make(opcode, std::move(operation)));
}

inline auto generateNodes(DreitonContext* ctx) {
    std::vector<Node*> generated_nodes;

    for (const auto& constant : ctx->constants) {
        generated_nodes.push_back(constant.get());
    }

    for (const auto& reference : ctx->references) {
        generated_nodes.push_back(reference.get());
    }

    for (const auto& function : ctx->functions) {
        generated_nodes.push_back(function.node.get());
    }

    return generated_nodes;
}

/// Context

DreitonContext* DreitonBuilder_CreateContext(const char* name) {
    return new DreitonContext(name);
}

void DreitonBuilder_DisposeContext(DreitonContext* ctx) {
    delete ctx;
}

void DreitonBuilder_DebugInformation(DreitonContext* ctx, bool value) {
}

const char* DreitonBuilder_GetErrorMessage(DreitonContext* ctx) {
    if (ctx->error_message.empty()) {
        return nullptr;
    }

    return ctx->error_message.c_str();
}

bool DreitonBuilder_EmitAssembly(DreitonContext* ctx, const char* path) {
    return false;
}

bool DreitonBuilder_EmitModule(DreitonContext* ctx, const char* path) {
    auto _file_stream = stdext::file::open(path, "wb");

    if (_file_stream == nullptr) {
        ctx->error_message = std::format("FileSystemError: Could not open file '{}' for writing.", path);
        return false;
    }

    auto output_stream = stdext::make_safe(_file_stream, stdext::file::close);

    try {
        auto nodes = generateNodes(ctx);
        auto payload_entries = Assembler::GenerateCode(nodes);
        auto payload_bytes = Image::GenerateModule(payload_entries);
        auto bytes_written = stdext::file::write(output_stream.get(), payload_bytes.data(), payload_bytes.size());

        if (bytes_written != payload_bytes.size()) {
            throw std::runtime_error("WriterError: Failed to write all payload bytes to disk.");
        }

        return true;
    }
    catch (const Assembler::CodeGenError& error) {
        ctx->error_message = std::format("CodeGenError: {}", error.what());
    }
    catch (const Image::WriterError& error) {
        ctx->error_message = std::format("WriterError: {}", error.what());
    }

    return false;
}

/// Constants declarations

int DreitonBuilder_CreateInteger(DreitonContext* ctx, const char* name, int32_t value) {
    return createConstant(ctx, IntegerNode::make(createConstantName(ctx, name), value));
}

int DreitonBuilder_CreateLong(DreitonContext* ctx, const char* name, int64_t value) {
    return createConstant(ctx, LongNode::make(createConstantName(ctx, name), value));
}

int DreitonBuilder_CreateFloat(DreitonContext* ctx, const char* name, float value) {
    return createConstant(ctx, FloatNode::make(createConstantName(ctx, name), value));
}

int DreitonBuilder_CreateDouble(DreitonContext* ctx, const char* name, double value) {
    return createConstant(ctx, DoubleNode::make(createConstantName(ctx, name), value));
}

int DreitonBuilder_CreateBytes(DreitonContext* ctx, const char* name, char* data, int size) {
    return createConstant(ctx, BytesNode::make(createConstantName(ctx, name), std::vector<char>(data, data + size)));
}

/// Function declarations

DreitonFunction* DreitonBuilder_CreateFunction(DreitonContext* ctx, const char* name) {
    ctx->functions.push_back(DreitonFunction(name, ctx));
    return &ctx->functions.back();
}

int DreitonBuilder_CreateReference(DreitonContext* ctx, const char* name) {
    auto index = ctx->references.size();
    auto reference = SymbolNode::make(NodeType::External, name);

    ctx->references.push_back(std::move(reference));
    return index;
}

int DreitonBuilder_CreateLabel(DreitonFunction* func, const char* name) {
    int index = func->labels.size();

    if (name == nullptr) {
        func->labels.push_back(std::format("L_{:04X}", index));
    }
    else {
        func->labels.push_back(name);
    }

    return index;
}

void DreitonBuilder_BindLabel(DreitonFunction* func, int label_id) {
    func->node->contents.push_back(LabelContent::make(getLabelName(func, label_id)));
}

void DreitonBuilder_SourceMark(DreitonFunction* func, const char* name, int line) {
    func->node->contents.push_back(SourceContent::make(name, line));
}

/// Local variable declarations

int DreitonBuilder_CreateLocal(DreitonFunction* func, const char* name) {
    int offset = func->locals.size();

    func->node->contents.push_back(LocalContent::make(name, offset));
    func->locals.push_back(name);
    func->node->locals++;

    return offset;
}

/// Register access

void DreitonBuilder_Load(DreitonFunction* func, uint8_t target) {
    appendInstruction(func, OP_LOAD, RegisterOperation::make(target));
}

void DreitonBuilder_Store(DreitonFunction* func, uint8_t target) {
    appendInstruction(func, OP_STORE, RegisterOperation::make(target));
}

void DreitonBuilder_LoadValue(DreitonFunction* func, int value) {
    appendInstruction(func, OP_LOADV, SourceOperation::make(value));
}

void DreitonBuilder_LoadConstant(DreitonFunction* func, int constant_id) {
    appendInstruction(func, OP_LOADK, SymbolOperation::make(OperationType::Constant, getConstantName(func->context, constant_id)));
}

void DreitonBuilder_LoadImmediate(DreitonFunction* func, uint8_t target, uint16_t value) {
    appendInstruction(func, OP_LOADI, SourceOperation::make(target, value));
}

void DreitonBuilder_MoveRegisters(DreitonFunction* func, uint8_t target, uint8_t source) {
    appendInstruction(func, OP_MOVE, RegisterOperation::make(target, source));
}

void DreitonBuilder_ExchangeRegisters(DreitonFunction* func, uint8_t left, uint8_t right) {
    appendInstruction(func, OP_EXCH, RegisterOperation::make(left, right));
}

/// Guard System

void DreitonBuilder_Save(DreitonFunction* func) {
    appendInstruction(func, OP_SAVE, nullptr);
}

void DreitonBuilder_Drop(DreitonFunction* func) {
    appendInstruction(func, OP_DROP, nullptr);
}

/// Stack push and pop

void DreitonBuilder_SendImmediate(DreitonFunction* func, int value) {
    appendInstruction(func, OP_SENDV, SourceOperation::make(value));
}

void DreitonBuilder_SendConstant(DreitonFunction* func, int constant_id) {
    appendInstruction(func, OP_SENDK, SymbolOperation::make(OperationType::Constant, getConstantName(func->context, constant_id)));
}

void DreitonBuilder_SendFunction(DreitonFunction* func, DreitonFunction* value) {
    appendInstruction(func, OP_SENDV, SymbolOperation::make(OperationType::Function, getFunctionReference(value)));
}

void DreitonBuilder_SendRegister(DreitonFunction* func, uint8_t target) {
    appendInstruction(func, OP_SENDR, RegisterOperation::make(target));
}

/// Core flow control

void DreitonBuilder_Return(DreitonFunction* func) {
    appendInstruction(func, OP_RET, nullptr);
}

void DreitonBuilder_Break(DreitonFunction* func) {
    appendInstruction(func, OP_BREAK, nullptr);
}

void DreitonBuilder_Raise(DreitonFunction* func) {
    appendInstruction(func, OP_RAISE, nullptr);
}

void DreitonBuilder_NoOperation(DreitonFunction* func) {
    DreitonBuilder_MoveRegisters(func, 0, 0);
}

/// Append interfaces

void DreitonBuilder_CallReference(DreitonFunction* func, int reference_index) {
    appendInstruction(func, OP_CALL, SymbolOperation::make(OperationType::Function, getFunctionReference(func->context, reference_index)));
}

void DreitonBuilder_CallFunction(DreitonFunction* func, DreitonFunction* func_value) {
    appendInstruction(func, OP_CALL, SymbolOperation::make(OperationType::Function, getFunctionReference(func_value)));
}

/// Branch Instructions

void DreitonBuilder_Branch(DreitonFunction* func, int label_id) {
    appendInstruction(func, OP_GOTO, SymbolOperation::make(OperationType::Label, getLabelName(func, label_id)));
}

void DreitonBuilder_BranchIfEqual(DreitonFunction* func, int label_id) {
    appendInstruction(func, OP_BEQ, SymbolOperation::make(OperationType::Label, getLabelName(func, label_id)));
}

void DreitonBuilder_BranchIfNotEqual(DreitonFunction* func, int label_id) {
    appendInstruction(func, OP_BNE, SymbolOperation::make(OperationType::Label, getLabelName(func, label_id)));
}

void DreitonBuilder_BranchIfLessThan(DreitonFunction* func, int label_id) {
    appendInstruction(func, OP_BLT, SymbolOperation::make(OperationType::Label, getLabelName(func, label_id)));
}

void DreitonBuilder_BranchIfLessOrEqual(DreitonFunction* func, int label_id) {
    appendInstruction(func, OP_BLE, SymbolOperation::make(OperationType::Label, getLabelName(func, label_id)));
}

void DreitonBuilder_BranchIfGreaterThan(DreitonFunction* func, int label_id) {
    appendInstruction(func, OP_BGT, SymbolOperation::make(OperationType::Label, getLabelName(func, label_id)));
}

void DreitonBuilder_BranchIfGreaterOrEqual(DreitonFunction* func, int label_id) {
    appendInstruction(func, OP_BGE, SymbolOperation::make(OperationType::Label, getLabelName(func, label_id)));
}

/// Cast Instruction

void DreitonBuilder_Cast(DreitonFunction* func, DreitonType from_type, DreitonType to_type, uint8_t target, uint8_t source) {
    auto castKey = CAST_KEY(from_type, to_type);

    if (!k_castInstructions.contains(castKey)) {
        return;
    }

    appendInstruction(func, k_castInstructions.at(castKey), RegisterOperation::make(target, source));
}

/// Comparison Instructions

void DreitonBuilder_Compare(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_ICMP;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LCMP;
            break;

        case DREITON_BUILDER_FLOAT:
            opcode = OP_FCMP;
            break;

        case DREITON_BUILDER_DOUBLE:
            opcode = OP_DCMP;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_IsEqual(DreitonFunction* func, DreitonType type, uint8_t target, int source) {
    appendInstruction(func, OP_SEQ, RegisterOperation::make(target, source));
}

void DreitonBuilder_NotEqual(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source) {
    appendInstruction(func, OP_SNE, RegisterOperation::make(target, source));
}

void DreitonBuilder_LessThan(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source) {
    appendInstruction(func, OP_SLT, RegisterOperation::make(target, source));
}

void DreitonBuilder_LessOrEqual(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source) {
    appendInstruction(func, OP_SLE, RegisterOperation::make(target, source));
}

void DreitonBuilder_GreaterThan(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source) {
    appendInstruction(func, OP_SGT, RegisterOperation::make(target, source));
}

void DreitonBuilder_GreaterOrEqual(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source) {
    appendInstruction(func, OP_SGE, RegisterOperation::make(target, source));
}

/// Logic Instructions

void DreitonBuilder_And(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_IAND;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LAND;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Or(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_IOR;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LOR;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Xor(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_IXOR;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LXOR;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Not(DreitonFunction* func, DreitonType type, uint8_t target, int source) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_INOT;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LNOT;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, source));
}

void DreitonBuilder_ShiftLeft(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_ISHL;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LSHL;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_ShiftRight(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_ISHR;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LSHR;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_ShiftArithmeticRight(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_ISAR;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LSAR;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Swap(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t source) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_ISWAP;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LSWAP;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, source));
}

/// Arithmetic Instructions

void DreitonBuilder_Add(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_IADD;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LADD;
            break;

        case DREITON_BUILDER_FLOAT:
            opcode = OP_FADD;
            break;

        case DREITON_BUILDER_DOUBLE:
            opcode = OP_DADD;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Sub(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_ISUB;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LSUB;
            break;

        case DREITON_BUILDER_FLOAT:
            opcode = OP_FSUB;
            break;

        case DREITON_BUILDER_DOUBLE:
            opcode = OP_DSUB;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Mul(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_IMUL;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LMUL;
            break;

        case DREITON_BUILDER_FLOAT:
            opcode = OP_FMUL;
            break;

        case DREITON_BUILDER_DOUBLE:
            opcode = OP_DMUL;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Div(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_IDIV;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LDIV;
            break;

        case DREITON_BUILDER_FLOAT:
            opcode = OP_FDIV;
            break;

        case DREITON_BUILDER_DOUBLE:
            opcode = OP_DDIV;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}

void DreitonBuilder_Rem(DreitonFunction* func, DreitonType type, uint8_t target, uint8_t left, uint8_t right) {
    Opcode opcode;

    switch (type) {
        case DREITON_BUILDER_INT:
            opcode = OP_IREM;
            break;

        case DREITON_BUILDER_LONG:
            opcode = OP_LREM;
            break;

        case DREITON_BUILDER_FLOAT:
            opcode = OP_FMOD;
            break;

        case DREITON_BUILDER_DOUBLE:
            opcode = OP_DMOD;
            break;

        default:
            return;
    }

    appendInstruction(func, opcode, RegisterOperation::make(target, left, right));
}
