// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "assembler/codegen.h"

#include "assembler/nodes.h"
#include "image/format.h"
#include "image/writer.h"

#include "dreiton-runtime/internal/instruction.h"

#include <stdext/crypto.hpp>
#include <stdext/hash_map.hpp>

#include <cstdint>
#include <format>
#include <string>

namespace Assembler {
    struct Label {
        const std::string& name;
        const std::uint32_t offset;
    };

    struct Relocation {
        const RelocType type;
        const std::string& name;
        const std::uint32_t offset;
    };

    struct CodeGenContext {
        stdext::hash_map<std::uint64_t, int> known_constants;
        stdext::hash_map<std::uint64_t, int> known_symbols;
        stdext::hash_map<std::string, int> constants;
        stdext::hash_map<std::string, int> functions;
        stdext::hash_map<std::string, int> labels;
        std::vector<Relocation> relocations;
        std::vector<Label> branches;
        std::uint32_t function_size;
        Image::ImageContext& context;

        CodeGenContext(Image::ImageContext& context)
            : context(context) {
        }
    };

    const auto k_constantType = stdext::hash_map<NodeType, ConstantType>{
        { NodeType::Integer, ConstantType::Int },
        { NodeType::Long, ConstantType::Long },
        { NodeType::Float, ConstantType::Float },
        { NodeType::Double, ConstantType::Double },
        { NodeType::Bytes, ConstantType::Bytes },
    };

    // Append functions

    uint32_t appendSymbolName(CodeGenContext& codegen, const std::string& value) {
        auto symbol_hash = stdext::crypto::hash::fnv(value.data(), value.size());

        if (codegen.known_symbols.contains(symbol_hash)) {
            return codegen.known_symbols.at(symbol_hash);
        }

        auto symbol_offset = codegen.context.symbol_data.size();

        codegen.known_symbols.insert(symbol_hash, symbol_offset);
        codegen.context.symbol_data.insert(codegen.context.symbol_data.end(), value.begin(), value.end());
        codegen.context.symbol_data.push_back('\0');

        return symbol_offset;
    }

    void appendConstant(CodeGenContext& codegen, ConstantType type, const std::string& name, const char* bytes, int size) {
        auto data_hash = stdext::crypto::hash::fnv(bytes, size);
        auto constant_hash = data_hash ^ (static_cast<uint64_t>(type) << 60);

        if (codegen.known_constants.contains(constant_hash)) {
            codegen.constants[name] = codegen.known_constants.at(constant_hash);
            return;
        }

        auto constant_index = codegen.context.constants.size();
        auto constant_offset = codegen.context.constant_data.size();

        codegen.known_constants[constant_hash] = constant_index;
        codegen.constants[name] = constant_index;

        codegen.context.constants.emplace_back(type, size, constant_offset);
        codegen.context.constant_data.insert(codegen.context.constant_data.end(), bytes, bytes + size);
    }

    void appendInstruction(CodeGenContext& codegen, Instruction instruction) {
        auto instruction_start = reinterpret_cast<char*>(&instruction.raw);
        auto instruction_end = instruction_start + sizeof(instruction);

        codegen.context.function_data.insert(codegen.context.function_data.end(), instruction_start, instruction_end);
        codegen.function_size += sizeof(instruction);
    }

    void appendVariableName(CodeGenContext& codegen, const std::string& func_name, const std::string& var_name, short offset) {
        auto variable_name = appendSymbolName(codegen, var_name);
        auto function_index = codegen.functions.at(func_name);

        codegen.context.locals.emplace_back(variable_name, function_index, offset);
    }

    void appendSourceMark(CodeGenContext& codegen, const std::string& func_name, const std::string& source, short line) {
        auto source_offset = appendSymbolName(codegen, source);
        auto function_index = codegen.functions.at(func_name);
        auto current_offset = codegen.context.function_data.size();

        codegen.context.sources.emplace_back(function_index, current_offset, source_offset, line);
    }

    /// Create functions

    int createFunction(CodeGenContext& codegen, FunctionType type, const std::string& name, uint16_t num_locals) {
        auto name_offset = appendSymbolName(codegen, name);
        auto current_offset = codegen.context.function_data.size();
        auto function_index = codegen.context.functions.size();

        codegen.functions.insert(name, codegen.context.functions.size());
        codegen.context.functions.emplace_back(type, name_offset, num_locals, current_offset);
        codegen.function_size = 0;

        return function_index;
    }

    void createLabel(CodeGenContext& codegen, const std::string& name) {
        codegen.labels.insert(name, codegen.function_size);
    }

    void createRelocation(CodeGenContext& codegen, RelocType type, const std::string& name) {
        auto offset = static_cast<int>(codegen.context.function_data.size());

        codegen.relocations.emplace_back(type, name, offset);
        codegen.context.relocations.emplace_back(type, offset);
    }

    void createBranchPoint(CodeGenContext& codegen, const std::string& name) {
        codegen.branches.emplace_back(name, codegen.context.function_data.size());
    }

    // Resolve functions

    void resolveBranches(CodeGenContext& codegen) {
        auto* instructions = codegen.context.function_data.data();

        for (const auto& [name, offset] : codegen.branches) {
            auto instruction = Instruction::reinterpret(instructions + offset);

            if (!codegen.labels.contains(name)) {
                throw CodeGenError(std::format("label '{}' not found", name));
            }

            instruction->value = codegen.labels.at(name);
        }

        codegen.branches.clear();
        codegen.labels.clear();
    }

    void resolveFunctionSize(CodeGenContext& codegen, int function_index) {
        codegen.context.functions[function_index].size = codegen.function_size;
    }

    void resolveRelocations(CodeGenContext& codegen) {
        auto* instructions = codegen.context.function_data.data();

        for (const auto& relocation : codegen.relocations) {
            auto* instruction = Instruction::reinterpret(instructions + relocation.offset);

            switch (relocation.type) {
                case RelocType::Constant:
                {
                    if (!codegen.constants.contains(relocation.name)) {
                        throw CodeGenError(std::format("constant '{}' not found", relocation.name));
                    }

                    instruction->value = codegen.constants.at(relocation.name);
                    break;
                }

                case RelocType::Function:
                {
                    if (!codegen.functions.contains(relocation.name)) {
                        throw CodeGenError(std::format("function '{}' not found", relocation.name));
                    }

                    instruction->value = codegen.functions.at(relocation.name);
                    break;
                }
            }
        }

        codegen.relocations.clear();
    }

    // Private methods

    void processInstruction(CodeGenContext& codegen, uint8_t opcode, Operation* operation) {
        switch (operation->type) {
            case OperationType::Constant:
            {
                auto operation_node = SymbolOperation::from(operation);
                auto instruction = Instruction();

                instruction.opcode = opcode;

                createRelocation(codegen, RelocType::Constant, operation_node->source);
                appendInstruction(codegen, instruction);
                break;
            }

            case OperationType::Function:
            {
                auto operation_node = SymbolOperation::from(operation);
                auto instruction = Instruction();

                instruction.opcode = opcode;

                createRelocation(codegen, RelocType::Function, operation_node->source);
                appendInstruction(codegen, instruction);
                break;
            }

            case OperationType::Label:
            {
                auto operation_node = SymbolOperation::from(operation);
                auto instruction = Instruction();

                instruction.opcode = opcode;

                createBranchPoint(codegen, operation_node->source);
                appendInstruction(codegen, instruction);
                break;
            }

            case OperationType::Value:
            {
                auto operation_node = SourceOperation::from(operation);
                auto instruction = Instruction();

                instruction.opcode = opcode;
                instruction.value = operation_node->source;

                appendInstruction(codegen, instruction);
                break;
            }

            case OperationType::Immediate:
            {
                auto operation_node = SourceOperation::from(operation);
                auto instruction = Instruction();

                instruction.opcode = opcode;
                instruction.target = operation_node->target;
                instruction.source = operation_node->source;

                appendInstruction(codegen, instruction);
                break;
            }

            case OperationType::Register:
            {
                auto operation_node = RegisterOperation::from(operation);
                auto instruction = Instruction();

                instruction.opcode = opcode;
                instruction.target = operation_node->target;
                instruction.left = operation_node->left;
                instruction.right = operation_node->right;

                appendInstruction(codegen, instruction);
                break;
            }
        }
    }

    void processContent(CodeGenContext& codegen, FunctionNode* func, Content* content) {
        switch (content->type) {
            case ContentType::Source:
            {
                auto* debug = SourceContent::from(content);

                appendSourceMark(codegen, func->name, debug->name, debug->line);
                break;
            }

            case ContentType::Local:
            {
                auto* debug = LocalContent::from(content);

                appendVariableName(codegen, func->name, debug->name, debug->offset);
                break;
            }

            case ContentType::Label:
            {
                auto* label = LabelContent::from(content);

                if (codegen.labels.contains(label->name)) {
                    throw CodeGenError(std::format("label '{}' is already defined", label->name));
                }

                createLabel(codegen, label->name);
                break;
            }

            case ContentType::Instruction:
            {
                auto* instruction = InstructionContent::from(content);

                if (instruction->operation == nullptr) {
                    appendInstruction(codegen, { .opcode = instruction->opcode });
                    break;
                }

                processInstruction(codegen, instruction->opcode, instruction->operation.get());
                break;
            }

            default:
            {
                throw CodeGenError(std::format("Unknown content type: {}", static_cast<int>(content->type)));
            }
        }
    }

    void processNode(CodeGenContext& codegen, Node* node) {
        switch (node->type) {
            case NodeType::Integer:
            {
                auto constant_node = IntegerNode::from(node);
                auto constant_data = reinterpret_cast<const char*>(&constant_node->value);

                appendConstant(codegen, ConstantType::Int, constant_node->name, constant_data, sizeof(uint32_t));
                break;
            }

            case NodeType::Long:
            {
                auto constant_node = LongNode::from(node);
                auto constant_data = reinterpret_cast<const char*>(&constant_node->value);

                appendConstant(codegen, ConstantType::Long, constant_node->name, constant_data, sizeof(uint64_t));
                break;
            }

            case NodeType::Float:
            {
                auto constant_node = FloatNode::from(node);
                auto constant_data = reinterpret_cast<const char*>(&constant_node->value);

                appendConstant(codegen, ConstantType::Float, constant_node->name, constant_data, sizeof(float));
                break;
            }

            case NodeType::Double:
            {
                auto constant_node = DoubleNode::from(node);
                auto constant_data = reinterpret_cast<const char*>(&constant_node->value);

                appendConstant(codegen, ConstantType::Double, constant_node->name, constant_data, sizeof(double));
                break;
            }

            case NodeType::Bytes:
            {
                auto constant_node = BytesNode::from(node);
                auto& constant_data = constant_node->values;

                appendConstant(codegen, ConstantType::Bytes, constant_node->name, constant_data.data(), constant_data.size());
                break;
            }

            case NodeType::External:
            {
                auto* symbol_node = SymbolNode::from(node);

                if (codegen.functions.contains(symbol_node->name)) {
                    throw CodeGenError(std::format("function name '{}' is already defined", symbol_node->name));
                }

                createFunction(codegen, FunctionType::External, symbol_node->name, 0);
                break;
            }

            case NodeType::Function:
            {
                auto* function_node = FunctionNode::from(node);

                if (codegen.functions.contains(function_node->name)) {
                    throw CodeGenError(std::format("function name '{}' is already defined", function_node->name));
                }

                int function_index = createFunction(codegen, FunctionType::Local, function_node->name, function_node->locals);

                for (auto& content : function_node->contents) {
                    processContent(codegen, function_node, content.get());
                }

                resolveBranches(codegen);
                resolveFunctionSize(codegen, function_index);
                break;
            }

            default:
            {
                throw CodeGenError(std::format("Unknown node type: {}", static_cast<int>(node->type)));
            }
        };
    }

    // Public functions

    Image::ImageContext GenerateCode(const std::vector<Node*>& nodes) {
        auto entries = Image::ImageContext();
        auto context = CodeGenContext(entries);

        for (const auto node : nodes) {
            processNode(context, node);
        }

        resolveRelocations(context);
        return entries;
    }

    Image::ImageContext GenerateCode(const std::vector<std::unique_ptr<Node>>& nodes) {
        auto entries = Image::ImageContext();
        auto context = CodeGenContext(entries);

        for (const auto& node : nodes) {
            processNode(context, node.get());
        }

        resolveRelocations(context);
        return entries;
    }
}
