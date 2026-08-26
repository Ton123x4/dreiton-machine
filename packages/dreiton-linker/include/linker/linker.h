// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "image/reader.h"
#include "image/writer.h"

#include <stdext/filesystem.hpp>

#include <stdexcept>
#include <string>
#include <vector>

namespace Linker {
    struct LinkError : public std::runtime_error {
        explicit LinkError(const std::string& message)
            : std::runtime_error(message) {
        }
    };

    Image::ImageContext LinkObjects(const std::vector<Image::ImageView*>& objects);
    Image::ImageContext LinkObjects(const std::vector<stdext::fs::path>& objects);
    Image::ImageContext LinkObjects(const stdext::fs::path& directory_path);
}
