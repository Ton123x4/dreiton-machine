// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include <stdext/memory.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Assembler {
    enum struct NodeType {
        Integer,
        Long,
        Float,
        Double,
        Bytes,
        External,
        Function
    };

    enum struct ContentType {
        Source,
        Local,
        Label,
        Instruction
    };

    enum struct OperationType {
        Constant,
        Function,
        Label,
        Value,
        Immediate,
        Register
    };

    // Base

    struct Node {
        const NodeType type;

        Node(NodeType type)
            : type(type) {
        }
    };

    struct Content {
        const ContentType type;

        Content(ContentType type)
            : type(type) {
        }
    };

    struct Operation {
        const OperationType type;

        Operation(OperationType type)
            : type(type) {
        }
    };

    /// Node

    struct SymbolNode : public stdext::safe_object<SymbolNode, Node> {
        const std::string name;

        SymbolNode(NodeType type, const std::string& name)
            : safe_object(type), name(name) {
        }
    };

    struct IntegerNode : public stdext::safe_object<IntegerNode, SymbolNode> {
        const uint32_t value;

        IntegerNode(const std::string& name, uint32_t value)
            : safe_object(NodeType::Integer, name), value(value) {
        }
    };

    struct LongNode : public stdext::safe_object<LongNode, SymbolNode> {
        const uint64_t value;

        LongNode(const std::string& name, uint64_t value)
            : safe_object(NodeType::Long, name), value(value) {
        }
    };

    struct FloatNode : public stdext::safe_object<FloatNode, SymbolNode> {
        const float value;

        FloatNode(const std::string& name, float value)
            : safe_object(NodeType::Float, name), value(value) {
        }
    };

    struct DoubleNode : public stdext::safe_object<DoubleNode, SymbolNode> {
        const double value;

        DoubleNode(const std::string& name, double value)
            : safe_object(NodeType::Double, name), value(value) {
        }
    };

    struct BytesNode : public stdext::safe_object<BytesNode, SymbolNode> {
        const std::vector<char> values;

        BytesNode(const std::string& name, const std::vector<char> values)
            : safe_object(NodeType::Bytes, name), values(values) {
        }
    };

    struct FunctionNode : public stdext::safe_object<FunctionNode, SymbolNode> {
        std::uint8_t locals;
        std::vector<std::unique_ptr<Content>> contents;

        FunctionNode(const std::string& name)
            : safe_object(NodeType::Function, name), locals(0) {
        }

        FunctionNode(const std::string& name, std::uint8_t locals, std::vector<std::unique_ptr<Content>>&& contents)
            : safe_object(NodeType::Function, name), locals(locals), contents(std::move(contents)) {
        }
    };

    /// Content

    struct SourceContent : public stdext::safe_object<SourceContent, Content> {
        const std::string name;
        const std::uint16_t line;

        SourceContent(const std::string& name, std::uint16_t line)
            : safe_object(ContentType::Source), name(name), line(line) {
        }
    };

    struct LocalContent : public stdext::safe_object<LocalContent, Content> {
        const std::string name;
        const std::uint16_t offset;

        LocalContent(const std::string& name, std::uint16_t offset)
            : safe_object(ContentType::Local), name(name), offset(offset) {
        }
    };

    struct LabelContent : public stdext::safe_object<LabelContent, Content> {
        const std::string name;

        LabelContent(const std::string& name)
            : safe_object(ContentType::Label), name(name) {
        }
    };

    struct InstructionContent : public stdext::safe_object<InstructionContent, Content> {
        const uint8_t opcode;
        std::unique_ptr<Operation> operation;

        InstructionContent(uint8_t opcode, std::unique_ptr<Operation> operation)
            : safe_object(ContentType::Instruction), opcode(opcode), operation(std::move(operation)) {
        }
    };

    // Operation

    struct SymbolOperation : public stdext::safe_object<SymbolOperation, Operation> {
        const std::string source;

        SymbolOperation(OperationType type, const std::string& source)
            : safe_object(type), source(source) {
        }
    };

    struct SourceOperation : public stdext::safe_object<SourceOperation, Operation> {
        const uint8_t target;
        const uint32_t source;

        SourceOperation(uint32_t source)
            : safe_object(OperationType::Value), target(0), source(source) {
        }

        SourceOperation(uint8_t target, uint16_t source)
            : safe_object(OperationType::Immediate), target(target), source(source) {
        }
    };


    struct RegisterOperation : public stdext::safe_object<RegisterOperation, Operation> {
        const uint8_t target;
        const uint8_t left;
        const uint8_t right;

        RegisterOperation(uint8_t target)
            : safe_object(OperationType::Register), target(target), left(0), right(0) {
        }

        RegisterOperation(uint8_t left, uint8_t right)
            : safe_object(OperationType::Register), target(0), left(left), right(right) {
        }

        RegisterOperation(uint8_t target, uint8_t left, uint8_t right)
            : safe_object(OperationType::Register), target(target), left(left), right(right) {
        }
    };
}
