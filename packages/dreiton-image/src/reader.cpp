// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "image/reader.h"

#include "image/format.h"

#include <stdext/filesystem.hpp>
#include <stdext/fstream.hpp>
#include <stdext_endian.h>

#include <exception>
#include <filesystem>

namespace Image {
    void parseImageHeader(ImageView* image, int size) {
#ifdef STDEXT_LITTLE_ENDIAN
        image->header->magic_word = STDEXT_BSWAP32(image->header->magic_word);
#else
        image->header->format_version = STDEXT_BSWAP16(image->header->format_version);
        image->header->feature_version = STDEXT_BSWAP16(image->header->feature_version);
        image->header->constant_table_count = STDEXT_BSWAP32(image->header->constant_table_count);
        image->header->function_table_count = STDEXT_BSWAP32(image->header->function_table_count);
        image->header->reloc_table_count = STDEXT_BSWAP32(image->header->reloc_table_count);
        image->header->local_table_count = STDEXT_BSWAP32(image->header->local_table_count);
        image->header->source_table_count = STDEXT_BSWAP32(image->header->source_table_count);
        image->header->symbols_data_size = STDEXT_BSWAP32(image->header->symbols_data_size);
        image->header->constant_data_size = STDEXT_BSWAP32(image->header->constant_data_size);
        image->header->function_data_size = STDEXT_BSWAP32(image->header->function_data_size);

        image->header->constant_table_offset = STDEXT_BSWAP32(image->header->constant_table_offset);
        image->header->function_table_offset = STDEXT_BSWAP32(image->header->function_table_offset);
        image->header->reloc_table_offset = STDEXT_BSWAP32(image->header->reloc_table_offset);
        image->header->local_table_offset = STDEXT_BSWAP32(image->header->local_table_offset);
        image->header->source_table_offset = STDEXT_BSWAP32(image->header->source_table_offset);
        image->header->constant_data_offset = STDEXT_BSWAP32(image->header->constant_data_offset);
        image->header->function_data_offset = STDEXT_BSWAP32(image->header->function_data_offset);
#endif

        if (image->header->magic_word != DREITON_IMAGE_MAGIC_WORD) {
            throw ReaderError("unknown file format");
        }

        if (image->header->format_version > DREITON_FORMAT_VERSION) {
            throw ReaderError("file format version not compatible.");
        }

        if (image->header->constant_table_offset > size) {
            throw ReaderError("constant table offset is invalid.");
        }

        if (image->header->function_table_offset > size) {
            throw ReaderError("function table offset is invalid.");
        }

        if (image->header->reloc_table_offset > size) {
            throw ReaderError("relocation table offset is invalid.");
        }

        if (image->header->local_table_offset > size) {
            throw ReaderError("local table offset is invalid.");
        }

        if (image->header->source_table_offset > size) {
            throw ReaderError("source table offset is invalid.");
        }

        if (image->header->symbols_data_offset > size) {
            throw ReaderError("symbols data offset is invalid.");
        }

        if (image->header->constant_data_offset > size) {
            throw ReaderError("constant data offset is invalid.");
        }

        if (image->header->function_data_offset > size) {
            throw ReaderError("function data offset is invalid.");
        }
    }

    void parseModuleSize(ImageView* image, int size) {
        auto expected_size = sizeof(ImageHeader);

        expected_size += image->header->constant_table_count * sizeof(ImageConstant);
        expected_size += image->header->function_table_count * sizeof(ImageFunction);
        expected_size += image->header->reloc_table_count * sizeof(ImageReloc);
        expected_size += image->header->local_table_count * sizeof(ImageLocal);
        expected_size += image->header->source_table_count * sizeof(ImageSource);
        expected_size += image->header->symbols_data_size;
        expected_size += image->header->constant_data_size;
        expected_size += image->header->function_data_size;

        if (expected_size > size) {
            throw ReaderError("module file is corrupted.");
        }
    }

    void parseModuleContent(ImageView* image, char* bytes) {
        auto header = image->header;

        image->constants = reinterpret_cast<ImageConstant*>(bytes + header->constant_table_offset);
        image->functions = reinterpret_cast<ImageFunction*>(bytes + header->function_table_offset);
        image->relocs = reinterpret_cast<ImageReloc*>(bytes + header->reloc_table_offset);
        image->locals = reinterpret_cast<ImageLocal*>(bytes + header->local_table_offset);
        image->sources = reinterpret_cast<ImageSource*>(bytes + header->source_table_offset);
        image->symbol_data = reinterpret_cast<char*>(bytes + header->symbols_data_offset);
        image->constant_data = reinterpret_cast<char*>(bytes + header->constant_data_offset);
        image->function_data = reinterpret_cast<char*>(bytes + header->function_data_offset);

        for (int i = 0; i < header->constant_table_count; i++) {
            auto& constant = image->constants[i];

#ifdef STDEXT_BIG_ENDIAN
            constant.length = STDEXT_BSWAP32(constant.length);
            constant.offset = STDEXT_BSWAP32(constant.offset);
#endif

            if (constant.type > ConstantType::Bytes || constant.offset > header->constant_data_size) {
                throw ReaderError("constant table is corrupted.");
            }
        }

        for (int i = 0; i < header->function_table_count; i++) {
            auto& function = image->functions[i];

#ifdef STDEXT_BIG_ENDIAN
            function.name = STDEXT_BSWAP32(function.name);
            function.locals = STDEXT_BSWAP16(function.locals);
            function.offset = STDEXT_BSWAP32(function.offset);
            function.size = STDEXT_BSWAP32(function.size);
#endif

            if (function.type > FunctionType::Local || function.name >= header->symbols_data_size || function.offset > header->function_data_size || function.size > header->function_data_size) {
                throw ReaderError("function table is corrupted.");
            }
        }

        for (int i = 0; i < header->reloc_table_count; i++) {
            auto& reloc = image->relocs[i];

#ifdef STDEXT_BIG_ENDIAN
            reloc.symbol = STDEXT_BSWAP32(reloc.symbol);
            reloc.offset = STDEXT_BSWAP32(reloc.offset);
#endif

            if (reloc.type > RelocType::Function || reloc.offset > header->function_data_size) {
                throw ReaderError("relocation table is corrupted.");
            }
        }

        for (int i = 0; i < header->local_table_count; i++) {
            auto& local = image->locals[i];

#ifdef STDEXT_BIG_ENDIAN
            local.name = STDEXT_BSWAP32(local.name);
            local.symbol = STDEXT_BSWAP32(local.symbol);
            local.offset = STDEXT_BSWAP16(local.offset);
#endif

            if (local.name >= header->symbols_data_size) {
                throw ReaderError("local table is corrupted.");
            }
        }

        for (int i = 0; i < header->source_table_count; i++) {
            auto& source = image->sources[i];

#ifdef STDEXT_BIG_ENDIAN
            source.symbol = STDEXT_BSWAP32(source.symbol);
            source.offset = STDEXT_BSWAP32(source.offset);
            source.source = STDEXT_BSWAP32(source.source);
            source.line = STDEXT_BSWAP16(source.line);
#endif

            if (source.offset > header->function_data_size) {
                throw ReaderError("source table is corrupted.");
            }
        }
    }

    ImageView* ParseModule(char* bytes, int size) {
        auto image = new ImageView({ .header = reinterpret_cast<ImageHeader*>(bytes) });

        try {
            parseImageHeader(image, size);
            parseModuleSize(image, size);
            parseModuleContent(image, bytes);
        }
        catch (...) {
            ReleaseModule(image);
            std::rethrow_exception(std::current_exception());
        }

        return image;
    }

    ImageView* LoadModule(const std::string& filename) {
        if (!stdext::fs::is_regular_file(filename)) {
            throw ReaderError("module file does not exist.");
        }

        auto file_size = stdext::fs::file_size(filename);

        if (file_size < sizeof(ImageHeader)) {
            throw ReaderError("module size is less than expected.");
        }

        if (file_size > UINT32_MAX) {
            throw ReaderError("module size is bigger than expected.");
        }

        auto file_stream = stdext::file::open(filename, "rb");

        if (file_stream == nullptr) {
            throw ReaderError("failed to open module file.");
        }

        auto file_bytes = new char[file_size];

        stdext::file::read(file_stream, file_bytes, file_size);
        stdext::file::close(file_stream);

        return ParseModule(file_bytes, file_size);
    }

    void ReleaseModule(ImageView* image) {
        delete[] image->header;
        delete image;
    }
}
