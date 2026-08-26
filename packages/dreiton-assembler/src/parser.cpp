// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "assembler/parser.h"

#include "assembler/nodes.h"

#include "dreiton-runtime/internal/opcodes.h"
#include "stdext/hash_map.hpp"

#include <stdext/filesystem.hpp>
#include <stdext/parser.hpp>
#include <stdext/scanner.hpp>
#include <stdext/string.hpp>
#include <stdext/token.hpp>

#include <cstdint>
#include <memory>
#include <string>

#define SOURCE_MAX 0xFFFFFF
#define IMMEDIATE_MAX UINT16_MAX

namespace Assembler {
    static const auto kNumericSystem = stdext::hash_map<stdext::tok_kind, int>{
        { stdext::tok_kind::binary, 2 },
        { stdext::tok_kind::octal, 8 },
        { stdext::tok_kind::integer, 10 },
        { stdext::tok_kind::hexadecimal, 16 }
    };

    static const auto kScannerConfig = stdext::scanner_config {
        .allow_new_line = true,
        .line_comment = ";"
    };

    auto convertNumber(const stdext::token& token, auto callback) {
        try {
            return callback();
        }
        catch (const std::invalid_argument& e) {
            throw stdext::syntax_error(token, "invalid argument");
        }
        catch (const std::out_of_range& e) {
            throw stdext::syntax_error(token, "out of range literal value");
        }
    }

    uint32_t parseInteger(stdext::eager_parser& parser, int limit) {
        auto token = parser.advance();

        if (!kNumericSystem.contains(token.kind)) {
            throw stdext::syntax_error(token, "numeric value expected here");
        }

        return convertNumber(token, [&] {
            auto code = kNumericSystem.at(token.kind);
            auto value = std::stoul(token.value, nullptr, code);

            if (value > limit) {
                throw std::out_of_range("integer literal is too large to be represented");
            }

            return value;
        });
    }

    uint64_t parseLong(stdext::eager_parser& parser, uint64_t limit) {
        auto token = parser.advance();

        if (!kNumericSystem.contains(token.kind)) {
            throw stdext::syntax_error(token, "numeric value expected here");
        }

        return convertNumber(token, [&] {
            auto code = kNumericSystem.at(token.kind);
            auto value = std::stoull(token.value, nullptr, code);

            if (value > limit) {
                throw std::out_of_range("big integer literal is too large to be represented");
            }

            return value;
        });
    }

    double parseFloat(stdext::eager_parser& parser) {
        auto token = parser.advance();

        if (token.kind != stdext::tok_kind::integer || token.kind != stdext::tok_kind::floating) {
            throw stdext::syntax_error(token, "numeric value expected here");
        }

        return convertNumber(token, [&] {
            return std::stod(token.value);
        });
    }

    std::string parseSymbol(stdext::eager_parser& parser) {
        auto identifier = parser.advance();

        if (identifier.kind != stdext::tok_kind::identifier) {
            throw stdext::syntax_error(identifier, "symbol name expected here");
        }

        return identifier.value;
    }

    std::uint8_t parseRegister(stdext::eager_parser& parser) {
        auto token = parser.advance();

        if (token.kind != stdext::tok_kind::currency) {
            throw stdext::syntax_error(token, "register expected here");
        }

        return parseInteger(parser, UINT8_MAX);
    }

    std::vector<char> parseBytes(stdext::eager_parser& parser) {
        auto data_array = std::vector<char>();
        bool expecting_value = true;

        while (!parser.is_end()) {
            if (expecting_value) {
                if (parser.match(stdext::tok_kind::new_line)) {
                    continue;
                }

                if (parser.check(stdext::tok_kind::string)) {
                    auto token = parser.advance();

                    for (char ch : token.value) {
                        data_array.push_back(static_cast<uint8_t>(ch));
                    }
                }
                else {
                    data_array.push_back(static_cast<uint8_t>(parseInteger(parser, UINT8_MAX)));
                }

                expecting_value = false;
            }
            else if (parser.match(stdext::tok_kind::comma)) {
                expecting_value = true;
            }
            else if (parser.match(stdext::tok_kind::new_line)) {
                break;
            }
            else {
                throw stdext::syntax_error(parser.peek(), "unexpected token in array literal");
            }
        }

        return data_array;
    }

    /// Operations

    std::unique_ptr<Operation> parseOperation_N(stdext::eager_parser& parser, Opcode opcode) {
        return nullptr;
    }

    std::unique_ptr<Operation> parseOperation_V(stdext::eager_parser& parser, Opcode opcode) {
        if (parser.match(stdext::tok_kind::identifier) || parser.match(stdext::tok_kind::string)) {
            return SymbolOperation::make(OperationType::Function, parseSymbol(parser));
        }

        return SourceOperation::make(parseInteger(parser, SOURCE_MAX));
    }

    std::unique_ptr<Operation> parseOperation_C(stdext::eager_parser& parser, Opcode opcode) {
        return SymbolOperation::make(OperationType::Constant, parseSymbol(parser));
    }

    std::unique_ptr<Operation> parseOperation_T(stdext::eager_parser& parser, Opcode opcode) {
        return SymbolOperation::make(OperationType::Label, parseSymbol(parser));
    }

    std::unique_ptr<Operation> parseOperation_F(stdext::eager_parser& parser, Opcode opcode) {
        return SymbolOperation::make(OperationType::Function, parseSymbol(parser));
    }

    std::unique_ptr<Operation> parseOperation_R(stdext::eager_parser& parser, Opcode opcode) {
        return RegisterOperation::make(parseRegister(parser));
    }

    std::unique_ptr<Operation> parseOperation_RI(stdext::eager_parser& parser, Opcode opcode) {
        auto target = parseRegister(parser);

        parser.consume(stdext::tok_kind::comma, "comma (,) expected here");

        auto source = parseInteger(parser, IMMEDIATE_MAX);

        return SourceOperation::make(target, source);
    }

    std::unique_ptr<Operation> parseOperation_RR(stdext::eager_parser& parser, Opcode opcode) {
        auto target = parseRegister(parser);

        parser.consume(stdext::tok_kind::comma, "comma (,) expected here");

        auto source = parseRegister(parser);

        return RegisterOperation::make(target, source);
    }

    std::unique_ptr<Operation> parseOperation_RRR(stdext::eager_parser& parser, Opcode opcode) {
        auto target = parseRegister(parser);

        parser.consume(stdext::tok_kind::comma, "comma (,) expected here");

        auto left = parseRegister(parser);

        parser.consume(stdext::tok_kind::comma, "comma (,) expected here");

        auto right = parseRegister(parser);

        return RegisterOperation::make(target, left, right);
    }

    /// Content

    std::unique_ptr<Content> parseInstruction(stdext::token identifier, stdext::eager_parser& parser) {
        for (char& ch : identifier.value) {
            ch = std::tolower(ch);
        }

        if (identifier.value == "nop") {
            return InstructionContent::make(OP_MOVE, RegisterOperation::make(0, 0));
        }

        #define OPDEF(O, N, T, S, B) if (identifier.value == N) return InstructionContent::make(O, parseOperation_##T(parser, O));
        #include "dreiton-runtime/internal/opcodes.def"
        #undef OPDEF

        throw stdext::syntax_error(identifier, "unknown instruction");
    }

    std::unique_ptr<Content> parseContent(stdext::eager_parser& parser) {
        auto identifier = parser.advance();

        if (parser.match(stdext::tok_kind::colon)) {
            return LabelContent::make(identifier.value);
        }

        return parseInstruction(identifier, parser);
    }

    std::uint16_t parseLocals(stdext::eager_parser& parser) {
        if (!parser.check(stdext::tok_kind::open_bracket)) {
            return 0;
        }

        auto max_locals = parseInteger(parser, IMMEDIATE_MAX);

        parser.consume(stdext::tok_kind::close_bracket, "close bracket expected");

        return max_locals;
    }

    std::vector<std::unique_ptr<Content>> parseFunction(stdext::eager_parser& parser) {
        auto contents = std::vector<std::unique_ptr<Content>>();

        parser.consume(stdext::tok_kind::open_brace, "open brace expected after function name");

        while (!parser.check(stdext::tok_kind::close_brace)) {
            auto next_token = parser.peek();

            switch (next_token.kind) {
                case stdext::tok_kind::string:
                case stdext::tok_kind::identifier:
                    contents.push_back(parseContent(parser));
                    break;

                case stdext::tok_kind::new_line:
                    parser.advance();
                    break;

                default:
                    throw stdext::syntax_error(next_token, "label or instruction expected inside function body");
            }
        }

        parser.consume(stdext::tok_kind::close_brace, "close brace expected at end of function body");

        return contents;
    }

    /// Nodes

    std::unique_ptr<Node> parseComponent(stdext::eager_parser& parser) {
        auto type = parser.consume(stdext::tok_kind::identifier, "identifier expected in constant expression");

        if (type.value == "external") {
            return SymbolNode::make(NodeType::External, parseSymbol(parser));
        }

        if (type.value == "function") {
            auto symbol_name = parseSymbol(parser);
            auto function_locals = parseLocals(parser);
            auto function_body = parseFunction(parser);

            return FunctionNode::make(symbol_name, function_locals, std::move(function_body));
        }

        if (type.value == "integer") {
            auto symbol_name = parseSymbol(parser);
            auto symbol_value = parseInteger(parser, UINT32_MAX);

            return IntegerNode::make(symbol_name, symbol_value);
        }

        if (type.value == "long") {
            auto symbol_name = parseSymbol(parser);
            auto symbol_value = parseLong(parser, UINT64_MAX);

            return LongNode::make(symbol_name, symbol_value);
        }

        if (type.value == "float") {
            auto symbol_name = parseSymbol(parser);
            auto symbol_value = parseFloat(parser);

            return FloatNode::make(symbol_name, symbol_value);
        }

        if (type.value == "double") {
            auto symbol_name = parseSymbol(parser);
            auto symbol_value = parseFloat(parser);

            return DoubleNode::make(symbol_name, symbol_value);
        }

        if (type.value == "bytes") {
            auto symbol_name = parseSymbol(parser);
            auto symbol_value = parseBytes(parser);

            return BytesNode::make(symbol_name, symbol_value);
        }

        throw stdext::syntax_error(type, "unexpected constant type");
    }

    /// Public

    std::vector<std::unique_ptr<Node>> ParseSource(const std::string& filename, const std::string& source) {
        auto scanner = stdext::scanner(filename, kScannerConfig);
        auto parser = stdext::eager_parser(scanner);
        auto nodes = std::vector<std::unique_ptr<Node>>();

        while (!parser.is_end()) {
            auto token = parser.advance();

            switch (token.kind) {
                case stdext::tok_kind::new_line:
                    break;

                case stdext::tok_kind::dot:
                    nodes.push_back(parseComponent(parser));
                    break;

                default:
                    throw stdext::syntax_error(token, "directive expected here");
            }
        }

        return nodes;
    }

    std::vector<std::unique_ptr<Node>> ParseFile(const std::string& filename) {
        return ParseSource(filename, stdext::fs::read_text(filename));
    }
}
