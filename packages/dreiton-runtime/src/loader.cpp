#define DREITON_IMPLEMENT

#include "context.h"
#include "dreiton_runtime.h"
#include "image/format.h"
#include "image/reader.h"

#include <stdext/filesystem.hpp>
#include <stdext/fstream.hpp>
#include <stdext/forge.hpp>
#include <stdext/logger.hpp>
#include <stdext_endian.h>

#include <cstring>

DreitonModule* Dreiton_LoadModule(const char* filename) {
    try {
        return Image::LoadModule(filename);
    }
    catch (const Image::ReaderError& error) {
        if constexpr (stdext::is_debug) {
            stdext::error("ReaderError: {}", error.what());
        }

        return nullptr;
    }
}

DreitonModule* Dreiton_CreateModule(DreitonModule* parent, char* bytes, int size) {
    try {
        return Image::ParseModule(bytes, size);
    }
    catch (const Image::ReaderError& error) {
        return nullptr;
    }
}

void Dreiton_ReleaseModule(DreitonModule* module) {
    Image::ReleaseModule(ImageView::reinterpret(module));
}

DreitonFunction* Dreiton_GetFunctionAt(DreitonModule* module, int index) {
    auto image_view = ImageView::reinterpret(module);

    if (index >= image_view->header->function_table_count) [[unlikely]] {
        return nullptr;
    }

    return &image_view->functions[index];
}

DreitonFunction* Dreiton_GetFunction(DreitonModule* module, const char* name) {
    auto image_view = ImageView::reinterpret(module);

    for (int index = 0; index < image_view->header->function_table_count; index++) {
        auto& function_info = image_view->functions[index];
        auto* function_name = &image_view->symbol_data[function_info.name];

        if (!strcmp(function_name, name)) [[unlikely]] {
            return &function_info;
        }
    }

    return nullptr;
}

DreitonFunction* Dreiton_GetLocalFunction(DreitonModule* module, const char* name) {
    auto function_ptr = Dreiton_GetFunction(module, name);

    if (function_ptr == nullptr) [[unlikely]] {
        return nullptr;
    }

    auto function_view = FunctionView::reinterpret(function_ptr);

    if (function_view->type == FunctionType::External) [[unlikely]] {
        return nullptr;
    }

    return function_ptr;
}

DreitonFunction* Dreiton_GetExternalFunction(DreitonModule* module, const char* name) {
    auto function_ptr = Dreiton_GetFunction(module, name);

    if (function_ptr == nullptr) [[unlikely]] {
        return nullptr;
    }

    auto function_view = FunctionView::reinterpret(function_ptr);

    if (function_view->type == FunctionType::Local) [[unlikely]] {
        return nullptr;
    }

    return function_ptr;
}

uint32_t Dreiton_GetFunctionOffset(DreitonFunction* func_ptr) {
    return FunctionView::reinterpret(func_ptr)->offset;
}

uint32_t Dreiton_GetSourceOffset(DreitonModule* module, const char* name, int line) {
    auto image_view = ImageView::reinterpret(module);

    for (int index = 0; index < image_view->header->source_table_count; index++) {
        auto& source_info = image_view->sources[index];
        auto* source_name = &image_view->symbol_data[source_info.source];

        if (!strcmp(source_name, name) && source_info.line == line) [[likely]] {
            return source_info.offset;
        }
    }

    return DREITON_INVALID;
}

const char* Dreiton_GetConstantData(DreitonModule* module, int index) {
    auto image_view = ImageView::reinterpret(module);

    if (index > image_view->header->constant_table_count) [[unlikely]] {
        return nullptr;
    }

    return &image_view->constant_data[image_view->constants[index].offset];
}

const char* Dreiton_GetFunctionName(DreitonModule* module, DreitonFunction* func_ptr) {
    auto image_view = ImageView::reinterpret(module);
    auto func_view = FunctionView::reinterpret(func_ptr);

    return &image_view->symbol_data[func_view->name];
}
