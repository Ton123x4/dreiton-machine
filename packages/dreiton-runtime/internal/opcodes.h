// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

enum Opcode {
    #define OPDEF(O, N, T, S, B) O = B,
    #include "opcodes.def"
    #undef OPDEF
};
