#pragma once

#include <stdext/memory.hpp>

#include <cstdint>

struct Instruction : public stdext::memory_view<Instruction> {
    union {
        struct {
            uint32_t opcode : 8;
            uint32_t value : 24;
        };

        struct {
            uint32_t : 8;
            uint32_t target : 8;
            uint32_t source : 16;
        };

        struct {
            uint32_t : 16;
            uint32_t left : 8;
            uint32_t right : 8;
        };

        uint32_t raw = 0;
    };
};
