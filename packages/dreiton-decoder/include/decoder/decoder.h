#pragma once

#include "dreiton-image/include/image/reader.h"
#include "dreiton-runtime/internal/instruction.h"

#include <string>

namespace Decoder {
    std::string DecodeInstruction(const Image::ImageView* image, const Instruction* instruction);

    std::string DecodeInstruction(const Image::ImageView* image, int function_start, int instruction_offset);
}
