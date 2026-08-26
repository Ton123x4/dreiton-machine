// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "assembler/nodes.h"
#include "image/writer.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace Assembler {
    struct CodeGenError : public std::runtime_error {
        CodeGenError(const std::string& message)
            : std::runtime_error(message) {
        }
    };

    Image::ImageContext GenerateCode(const std::vector<Node*>& nodes);
    Image::ImageContext GenerateCode(const std::vector<std::unique_ptr<Node>>& nodes);
}
