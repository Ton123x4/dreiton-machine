// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "decoder.h"

#include "decoder/decoder.h"
#include "image/format.h"
#include "image/reader.h"

#include <stdext/console.hpp>
#include <stdext/hash_map.hpp>

#include <cstring>

static const stdext::hash_map<ConstantType, const char*> k_constantMnemonics = {
    { ConstantType::Int, ".integer" },
    { ConstantType::Long, ".long" },
    { ConstantType::Float, ".float" },
    { ConstantType::Double, ".double" },
    { ConstantType::Bytes, ".bytes" },
};

inline const char* getSymbolName(const Image::ImageView* image, uint32_t name_offset) {
    return image->symbol_data + name_offset;
}

void PrintHeader(const Image::ImageView* image) {
    const ImageHeader* header = image->header;

    stdext::println("Module Image:");
    stdext::println("  Image version:               {}", header->format_version);
    stdext::println("  Feature version:             {}", header->feature_version);
    stdext::println("  Constant table count:        {}", header->constant_table_count);
    stdext::println("  Constant table offset:       {}", header->constant_table_offset);
    stdext::println("  Function table count:        {}", header->function_table_count);
    stdext::println("  Function table offset:       {}", header->function_table_offset);
    stdext::println("  Reloc table count:           {}", header->reloc_table_count);
    stdext::println("  Reloc table offset:          {}", header->reloc_table_offset);
    stdext::println("  Local table count:           {}", header->local_table_count);
    stdext::println("  Local table offset:          {}", header->local_table_offset);
    stdext::println("  Source table count:          {}", header->source_table_count);
    stdext::println("  Source table offset:         {}", header->source_table_offset);
    stdext::println("  Symbols data size:           {}", header->symbols_data_size);
    stdext::println("  Symbols data offset:         {}", header->symbols_data_offset);
    stdext::println("  Constant data size:          {}", header->constant_data_size);
    stdext::println("  Constant data offset:        {}", header->constant_data_offset);
    stdext::println("  Function data size:          {}", header->function_data_size);
    stdext::println("  Function data offset:        {}", header->function_data_offset);
    stdext::println();
}

void PrintRelocations(const Image::ImageView* image) {
    stdext::println("Relocations:");
    stdext::println("    Index Address       Type");

    for (uint32_t i = 0; i < image->header->reloc_table_count; ++i) {
        const auto& reloc = image->relocs[i];
        const char* type_name = reloc.type == RelocType::Constant ? "Constant" : "Function";

        stdext::println("    {:5} {:08x}      {}  ", i, reloc.offset, type_name);
    }

    stdext::println();
}

void PrintLocals(const Image::ImageView* image) {
    stdext::println("Locals:");
    stdext::println("    Index Function Address       Name");

    for (uint32_t i = 0; i < image->header->local_table_count; ++i) {
        auto& local = image->locals[i];
        auto* local_name = getSymbolName(image, local.name);

        stdext::println("    {:5} {:8} {:08x}     {}", i, local.symbol, local.offset, local_name);
    }

    stdext::println();
}

void PrintLines(const Image::ImageView* image) {
    stdext::println("Source Lines:");
    stdext::println("    Index Function Address       Source   Line");

    for (uint32_t i = 0; i < image->header->source_table_count; ++i) {
        auto& source = image->sources[i];

        stdext::println("    {:5} {:8} {:08x}     {:6} {:6}", i, source.symbol, source.offset, source.source, source.line);
    }

    stdext::println();
}

void PrintFunctions(const Image::ImageView* image) {
    stdext::println("Functions:");
    stdext::println("    Index Address       Type  Name");

    for (uint32_t i = 0; i < image->header->function_table_count; ++i) {
        auto& function = image->functions[i];
        auto* type_name = function.type == FunctionType::External ? "External" : "Local";
        auto* function_name = getSymbolName(image, function.name);

        stdext::println("    {:5} {:08x}  {:>9} {}", i, function.offset, type_name, function_name);
    }

    stdext::println();
}

inline auto DumpConstant(const ImageConstant& constant, const char* constant_data, uint32_t index) {
    auto constant_name = std::format("C_{:04X}", index);
    auto* constant_mnemonic = k_constantMnemonics.at(constant.type);

    stdext::print("{} {} ", constant_mnemonic, constant_name);

    auto indent_size = std::strlen(constant_mnemonic) + 1 + constant_name.length() + 1;

    switch (constant.type) {
        case ConstantType::Bytes:
        {
            uint32_t bytes_counter = 0;

            for (uint32_t byte_index = 0; byte_index < constant.length; byte_index++) {
                if (bytes_counter == 10) {
                    stdext::println(",");
                    stdext::print("{:<{}}", "", indent_size);
                    bytes_counter = 0;
                }
                else if (byte_index > 0) {
                    std::printf(", ");
                }

                stdext::print("0x{:02x}", static_cast<uint8_t>(constant_data[byte_index]));
                bytes_counter++;
            }

            stdext::println();
            break;
        }

        default:
        {
            std::string bytes;

            for (int byte_index = 0; byte_index < constant.length; ++byte_index) {
                bytes += std::format("{:02X}", static_cast<uint8_t>(constant_data[byte_index]));
            }

            stdext::println("0x{}", bytes);
            break;
        }
    }
}

void DumpConstants(const Image::ImageView* image) {
    for (uint32_t i = 0; i < image->header->constant_table_count; ++i) {
        auto& constant = image->constants[i];
        auto* constant_data = image->constant_data + constant.offset;

        DumpConstant(constant, constant_data, i);
    }

    stdext::println();
}

void DumpFunctions(const Image::ImageView* image) {
    for (uint32_t i = 0; i < image->header->function_table_count; ++i) {
        auto& function = image->functions[i];

        if (function.type == FunctionType::Local) {
            continue;
        }

        stdext::println(".external {}", getSymbolName(image, function.name));
    }

    stdext::println();

    for (uint32_t i = 0; i < image->header->function_table_count; ++i) {
        auto& function = image->functions[i];

        if (function.type == FunctionType::External) {
            continue;
        }

        auto* function_name = getSymbolName(image, function.name);

        if (function.locals == 0) {
            stdext::println(".function {} {{", function_name);
        }
        else {
            stdext::println(".function {} [{}] {{", function_name, function.locals);
        }

        for (uint32_t byte_offset = 0; byte_offset < function.size; byte_offset += sizeof(Instruction)) {
            stdext::println("    {}", Decoder::DecodeInstruction(image, function.offset, byte_offset));
        }

        stdext::println("}}\n");
    }
}
