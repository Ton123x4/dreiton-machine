// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#pragma once

#include <cstdint>

#define DREITON_IMAGE_MAGIC_WORD 0x7F646566
#define DREITON_FORMAT_VERSION 1
#define DREITON_FEATURE_VERSION 1

enum class ConstantType : uint8_t {
    Int,
    Long,
    Float,
    Double,
    Bytes
};

enum class FunctionType : uint8_t {
    External,
    Local
};

enum class RelocType : uint8_t {
    Constant,
    Function
};

#pragma pack(push, 1)

struct ImageHeader {
    uint32_t magic_word;
    uint16_t format_version;
    uint16_t feature_version;
    uint32_t constant_table_count;
    uint32_t constant_table_offset;
    uint32_t function_table_count;
    uint32_t function_table_offset;
    uint32_t reloc_table_count;
    uint32_t reloc_table_offset;
    uint32_t local_table_count;
    uint32_t local_table_offset;
    uint32_t source_table_count;
    uint32_t source_table_offset;
    uint32_t symbols_data_size;
    uint32_t symbols_data_offset;
    uint32_t constant_data_size;
    uint32_t constant_data_offset;
    uint32_t function_data_size;
    uint32_t function_data_offset;
};

struct ImageConstant {
    ConstantType type;
    uint32_t length;
    uint32_t offset;
};

struct ImageFunction {
    FunctionType type;
    uint32_t name;
    uint16_t locals;
    uint32_t offset;
    uint32_t size;
};

struct ImageReloc {
    RelocType type;
    uint32_t offset;
};

struct ImageLocal {
    uint32_t name;
    uint32_t symbol;
    uint16_t offset;
};

struct ImageSource {
    uint32_t symbol;
    uint32_t offset;
    uint32_t source;
    uint16_t line;
};

#pragma pack(pop)
