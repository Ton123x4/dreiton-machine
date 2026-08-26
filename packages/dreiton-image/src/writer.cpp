// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "image/writer.h"

#include "image/format.h"

#include <stdext/fstream.hpp>
#include <stdext/memory.hpp>
#include <stdext_endian.h>

#include <format>

namespace Image {
    inline void initImageHeader(const ImageContext& entries, ImageHeader& output_header) {
        output_header.magic_word = DREITON_IMAGE_MAGIC_WORD;
        output_header.format_version = DREITON_FORMAT_VERSION;
        output_header.feature_version = DREITON_FEATURE_VERSION;
        output_header.constant_table_count = entries.constants.size();
        output_header.function_table_count = entries.functions.size();
        output_header.reloc_table_count = entries.relocations.size();
        output_header.local_table_count = entries.locals.size();
        output_header.source_table_count = entries.sources.size();
        output_header.symbols_data_size = entries.symbol_data.size();
        output_header.constant_data_size = entries.constant_data.size();
        output_header.function_data_size = entries.function_data.size();
        output_header.constant_table_offset = sizeof(ImageHeader);
        output_header.function_table_offset = output_header.constant_table_offset + output_header.constant_table_count * sizeof(ImageConstant);
        output_header.reloc_table_offset = output_header.function_table_offset + output_header.function_table_count * sizeof(ImageFunction);
        output_header.local_table_offset = output_header.reloc_table_offset + output_header.reloc_table_count * sizeof(ImageReloc);
        output_header.source_table_offset = output_header.local_table_offset + output_header.local_table_count * sizeof(ImageLocal);
        output_header.symbols_data_offset = output_header.source_table_offset + output_header.source_table_count * sizeof(ImageSource);
        output_header.constant_data_offset = output_header.symbols_data_offset + output_header.symbols_data_size;
        output_header.function_data_offset = output_header.constant_data_offset + output_header.constant_data_size;
    }

    inline void swapHeaderFields(ImageHeader& header) {
#ifdef STDEXT_LITTLE_ENDIAN
        header.magic_word = STDEXT_BSWAP32(header.magic_word);
#else
        header.format_version = STDEXT_BSWAP16(header.format_version);
        header.feature_version = STDEXT_BSWAP16(header.feature_version);
        header.constant_table_count = STDEXT_BSWAP32(header.constant_table_count);
        header.constant_table_offset = STDEXT_BSWAP32(header.constant_table_offset);
        header.function_table_count = STDEXT_BSWAP32(header.function_table_count);
        header.function_table_offset = STDEXT_BSWAP32(header.function_table_offset);
        header.reloc_table_count = STDEXT_BSWAP32(header.reloc_table_count);
        header.reloc_table_offset = STDEXT_BSWAP32(header.reloc_table_offset);
        header.local_table_count = STDEXT_BSWAP32(header.local_table_count);
        header.local_table_offset = STDEXT_BSWAP32(header.local_table_offset);
        header.source_table_count = STDEXT_BSWAP32(header.source_table_count);
        header.source_table_offset = STDEXT_BSWAP32(header.source_table_offset);
        header.symbols_data_size = STDEXT_BSWAP32(header.symbols_data_size);
        header.symbols_data_offset = STDEXT_BSWAP32(header.symbols_data_offset);
        header.constant_data_size = STDEXT_BSWAP32(header.constant_data_size);
        header.constant_data_offset = STDEXT_BSWAP32(header.constant_data_offset);
        header.function_data_size = STDEXT_BSWAP32(header.function_data_size);
        header.function_data_offset = STDEXT_BSWAP32(header.function_data_offset);
#endif
    }

    inline void swapImageEntries(const ImageContext& entries) {
#ifdef STDEXT_BIG_ENDIAN
        for (auto& constant : entries.constants) {
            constant.length = STDEXT_BSWAP32(constant.length);
            constant.offset = STDEXT_BSWAP32(constant.offset);
        }

        for (auto& function : entries.functions) {
            function.name = STDEXT_BSWAP32(function.name);
            function.locals = STDEXT_BSWAP16(function.locals);
            function.offset = STDEXT_BSWAP32(function.offset);
            function.size = STDEXT_BSWAP32(function.size);
        }

        for (auto& reloc : entries.relocations) {
            reloc.symbol = STDEXT_BSWAP32(reloc.symbol);
            reloc.offset = STDEXT_BSWAP32(reloc.offset);
        }

        for (auto& local : entries.locals) {
            local.name = STDEXT_BSWAP32(local.name);
            local.symbol = STDEXT_BSWAP32(local.symbol);
            local.offset = STDEXT_BSWAP16(local.offset);
        }

        for (auto& source : entries.sources) {
            source.symbol = STDEXT_BSWAP32(source.symbol);
            source.offset = STDEXT_BSWAP32(source.offset);
            source.source = STDEXT_BSWAP32(source.source);
            source.line = STDEXT_BSWAP16(source.line);
        }
#endif
    }

    inline void outputData(std::vector<char>& output_buffer, const void* data, int size) {
        auto data_start = reinterpret_cast<const char*>(data);
        auto data_end = reinterpret_cast<const char*>(data_start + size);

        output_buffer.insert(output_buffer.end(), data_start, data_end);
    }

    std::vector<char> GenerateModule(const ImageContext& entries) {
        auto output_buffer = std::vector<char>();
        auto output_header = ImageHeader();

        initImageHeader(entries, output_header);
        swapHeaderFields(output_header);
        swapImageEntries(entries);

        outputData(output_buffer, &output_header, sizeof(output_header));
        outputData(output_buffer, entries.constants.data(), entries.constants.size() * sizeof(ImageConstant));
        outputData(output_buffer, entries.functions.data(), entries.functions.size() * sizeof(ImageFunction));
        outputData(output_buffer, entries.relocations.data(), entries.relocations.size() * sizeof(ImageReloc));
        outputData(output_buffer, entries.locals.data(), entries.locals.size() * sizeof(ImageLocal));
        outputData(output_buffer, entries.sources.data(), entries.sources.size() * sizeof(ImageSource));
        outputData(output_buffer, entries.symbol_data.data(), entries.symbol_data.size());
        outputData(output_buffer, entries.constant_data.data(), entries.constant_data.size());
        outputData(output_buffer, entries.function_data.data(), entries.function_data.size());

        return output_buffer;
    }

    void GenerateModule(const ImageContext& entries, FILE* output) {
        auto payload = Image::GenerateModule(entries);
        auto written = stdext::file::write(output, payload.data(), payload.size());

        if (written != payload.size()) {
            throw WriterError(std::format("failed to write payload ({} of {} bytes written)", written, payload.size()));
        }
    }

    void GenerateModule(const ImageContext& entries, const std::string& output) {
        auto output_stream = stdext::make_safe(stdext::file::open(output, "wb"), stdext::file::close);

        if (output_stream == nullptr) {
            throw WriterError(std::format("failed to open output file: '{}'", output));
        }

        GenerateModule(entries, output_stream.get());
    }
}
