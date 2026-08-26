#include "decoder/decoder.h"
#include "dreiton-runtime/internal/opcodes.h"

#include <stdext/hash_map.hpp>

#include <format>

namespace Decoder {
    static const stdext::hash_map<Opcode, const char*> k_opcodeMnemoincs = {
        #define OPDEF(O, N, T, S, B) { O, N },
        #include "dreiton-runtime/internal/opcodes.def"
        #undef OPDEF
    };

    inline const char* getSymbolName(const Image::ImageView* image, uint32_t name_offset) {
        return image->symbol_data + name_offset;
    }

    inline std::string decodeN(const Image::ImageView* image, const Instruction* instruction) {
        return "";
    }

    inline std::string decodeV(const Image::ImageView* image, const Instruction* instruction) {
        return std::format("{}", instruction->value);
    }

    inline std::string decodeC(const Image::ImageView* image, const Instruction* instruction) {
        return std::format("C_{:04X}", instruction->value);
    }

    inline std::string decodeF(const Image::ImageView* image, const Instruction* instruction) {
        return getSymbolName(image, image->functions[instruction->value].name);
    }

    inline std::string decodeT(const Image::ImageView* image, const Instruction* instruction) {
        return std::format("L_{:04X}", instruction->value / sizeof(Instruction));
    }

    inline std::string decodeR(const Image::ImageView* image, const Instruction* instruction) {
        return std::format("${}", instruction->target);
    }

    inline std::string decodeRI(const Image::ImageView* image, const Instruction* instruction) {
        return std::format("${}, {}", instruction->target, instruction->source);
    }

    inline std::string decodeRR(const Image::ImageView* image, const Instruction* instruction) {
        return std::format("${}, ${}", instruction->left, instruction->right);
    }

    inline std::string decodeRRR(const Image::ImageView* image, const Instruction* instruction) {
        return std::format("${}, ${}, ${}", instruction->target, instruction->left, instruction->right);
    }

    std::string DecodeInstruction(const Image::ImageView* image, const Instruction* instruction) {
        auto opcode = static_cast<Opcode>(instruction->opcode);
        auto mnemonic = k_opcodeMnemoincs.at(opcode);

        switch (opcode) {
            #define OPDEF(O, N, T, S, B) case O: return std::format("{:<7}{}", mnemonic, decode##T(image, instruction));
            #include "dreiton-runtime/internal/opcodes.def"
            #undef OPDEF
        }

        return mnemonic;
    }

    std::string DecodeInstruction(const Image::ImageView* image, int function_start, int instruction_offset) {
        auto instruction = reinterpret_cast<Instruction*>(image->function_data + function_start + instruction_offset);
        auto offset = static_cast<int>(instruction_offset / sizeof(Instruction));

        return std::format("L_{:04X}: {}", offset, DecodeInstruction(image, instruction));
    }
}
