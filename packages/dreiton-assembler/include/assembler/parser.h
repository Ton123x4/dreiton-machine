// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include "nodes.h"

#include <memory>
#include <string>
#include <vector>

namespace Assembler {
    std::vector<std::unique_ptr<Node>> ParseFile(const std::string& filename);
    std::vector<std::unique_ptr<Node>> ParseSource(const std::string& filename, const std::string& source);
}
