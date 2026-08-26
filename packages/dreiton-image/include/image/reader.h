// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "format.h"

#include <stdexcept>
#include <string>

namespace Image {
    struct ReaderError : public std::runtime_error {
        explicit ReaderError(const std::string& message)
            : std::runtime_error(message) {
        }
    };

    struct ImageView {
        ImageHeader* header;
        ImageConstant* constants;
        ImageFunction* functions;
        ImageReloc* relocs;
        ImageLocal* locals;
        ImageSource* sources;
        char* symbol_data;
        char* constant_data;
        char* function_data;
    };

    ImageView* ParseModule(char* bytes, int size);
    ImageView* LoadModule(const std::string& filename);
    void ReleaseModule(ImageView* container);
}
