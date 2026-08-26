// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "format.h"

#include <stdexcept>
#include <string>
#include <vector>

namespace Image {
    struct WriterError : public std::runtime_error {
        explicit WriterError(const std::string& message)
            : std::runtime_error(message) {
        }
    };

    struct ImageContext {
        std::vector<ImageConstant> constants;
        std::vector<ImageFunction> functions;
        std::vector<ImageReloc> relocations;
        std::vector<ImageLocal> locals;
        std::vector<ImageSource> sources;
        std::vector<char> symbol_data;
        std::vector<char> constant_data;
        std::vector<char> function_data;
    };

    std::vector<char> GenerateModule(const ImageContext& entries);
    void GenerateModule(const ImageContext& entries, FILE* output);
    void GenerateModule(const ImageContext& entries, const std::string& output);
}
