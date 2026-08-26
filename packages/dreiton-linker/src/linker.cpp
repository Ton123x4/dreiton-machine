// The Dreiton Authors - Copyright 2024-2026
// Use of this source code is subject to the terms and conditions defined in LICENSE.

#include "linker/linker.h"

#include "image/format.h"
#include "image/reader.h"
#include "image/writer.h"

#include "dreiton-runtime/internal/instruction.h"

#include <stdext/crypto.hpp>
#include <stdext/filesystem.hpp>
#include <stdext/hash_map.hpp>
#include <stdext/logger.hpp>
#include <stdext/memory.hpp>
#include <stdext/thread.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace Linker {
    using SafeImageView = std::unique_ptr<Image::ImageView, decltype(&Image::ReleaseModule)>;

    struct LinkContext {
        const std::vector<Image::ImageView*>& objects;
        Image::ImageContext& builder;

        std::vector<uint32_t> constant_references;
        stdext::hash_map<uint64_t, int> known_constants;
        stdext::hash_map<std::string, uint32_t> known_symbols;
        stdext::hash_map<std::string, uint32_t> known_functions;
    };

    struct PreparedSymbol {
        const char* name;
        std::size_t length;
    };

    struct PreparedConstant {
        ConstantType type;
        uint64_t hash;
        uint32_t length;
        const char* data;
    };

    struct PreparedObject {
        std::vector<PreparedSymbol> symbols;
        std::vector<PreparedConstant> constants;
    };

    inline void consolidateSymbols(LinkContext& context, const PreparedObject& prepared) {
        stdext::debug("Linker: consolidating {} symbol(s)", prepared.symbols.size());

        for (auto& symbol : prepared.symbols) {
            if (!context.known_symbols.contains(symbol.name)) {
                auto symbol_offset = static_cast<uint32_t>(context.builder.symbol_data.size());

                context.known_symbols.insert(symbol.name, symbol_offset);
                context.builder.symbol_data.insert(context.builder.symbol_data.end(), symbol.name, symbol.name + symbol.length);

                stdext::debug("Linker: registered new symbol '{}' at offset {}", symbol.name, symbol_offset);
            }
            else {
                stdext::debug("Linker: symbol '{}' already known, skipping", symbol.name);
            }
        }
    }

    inline void consolidateConstants(LinkContext& context, const PreparedObject& prepared) {
        stdext::debug("Linker: consolidating {} constant(s)", prepared.constants.size());

        context.constant_references.resize(prepared.constants.size());

        for (uint32_t index = 0; index < prepared.constants.size(); index++) {
            auto& constant = prepared.constants[index];
            auto known_it = context.known_constants.find(constant.hash);

            if (known_it == context.known_constants.end()) {
                // First time seeing this constant: append its bytes to the
                // builder's constant_data blob and register a new table entry.
                auto new_constant_info = ImageConstant();

                auto new_offset = static_cast<uint32_t>(context.builder.constant_data.size());
                auto global_index = static_cast<uint32_t>(context.builder.constants.size());

                new_constant_info.type = constant.type;
                new_constant_info.offset = new_offset;
                new_constant_info.length = constant.length;

                context.builder.constant_data.insert(context.builder.constant_data.end(), constant.data, constant.data + constant.length);
                context.known_constants.insert(constant.hash, global_index);
                context.builder.constants.push_back(new_constant_info);
                context.constant_references[index] = global_index;

                stdext::debug("Linker: registered new constant hash={} global_index={} length={}", constant.hash, global_index, constant.length);
            }
            else {
                // Already merged from a previous object: just point at the
                // existing global constant instead of duplicating the bytes.
                context.constant_references[index] = known_it->second;

                stdext::debug("Linker: constant hash={} already known, reusing global_index={}", constant.hash, known_it->second);
            }
        }
    }

    inline void processFunctions(LinkContext& context, Image::ImageView* object) {
        stdext::debug("Linker: processing functions for object at {}", static_cast<const void*>(object));

        auto payload_start = object->function_data;
        auto payload_end = payload_start + object->header->function_data_size;
        auto payload_offset = static_cast<uint32_t>(context.builder.function_data.size());

        stdext::debug("Linker: appending function_data blob of size {} at payload_offset {}", object->header->function_data_size, payload_offset);

        // Append this object's entire function bytecode blob as-is, individual
        // function offsets get rebased below by adding payload_offset.
        context.builder.function_data.insert(context.builder.function_data.end(), payload_start, payload_end);

        // Local (per-object) function table index -> global function table index.
        // Needed to rewrite Function-type relocations further down.
        auto local_to_global = std::vector<uint32_t>(object->header->function_table_count);

        // Walk this object's function table, merging each entry into the
        // builder's global function table (deduping External declarations
        // against a later Local definition, and detecting duplicate definitions).
        for (uint32_t index = 0; index < object->header->function_table_count; index++) {
            auto& function_info = object->functions[index];
            auto function_name = std::string(&object->symbol_data[function_info.name]);
            auto known_it = context.known_functions.find(function_name);

            if (known_it == context.known_functions.end()) {
                // First time seeing this function name: register a brand new
                // global entry, rebasing its name index and code offset.
                auto new_function_info = function_info;

                new_function_info.name = context.known_symbols[function_name];
                new_function_info.offset += payload_offset;

                auto global_index = static_cast<uint32_t>(context.builder.functions.size());

                context.known_functions.insert(function_name, global_index);
                context.builder.functions.push_back(new_function_info);
                local_to_global[index] = global_index;

                stdext::debug("Linker: registered new function '{}' local_index={} global_index={}", function_name, index, global_index);
            }
            else {
                // Function name already known from a previous object: either
                // promote a placeholder External to a real Local definition,
                // reject a second Local definition as a duplicate symbol, or
                // (implicitly) leave an existing Local/External pairing as-is.
                auto global_index = known_it->second;
                auto& existing_function = context.builder.functions[global_index];

                if (existing_function.type == FunctionType::External && function_info.type == FunctionType::Local) {
                    existing_function.type = FunctionType::Local;
                    existing_function.offset = function_info.offset + payload_offset;
                    existing_function.size = function_info.size;

                    stdext::debug("Linker: promoted external symbol '{}' to local definition global_index={}", function_name, global_index);
                }
                else if (existing_function.type == FunctionType::Local && function_info.type == FunctionType::Local) {
                    stdext::debug("Linker: duplicate local definition detected for '{}'", function_name);

                    throw LinkError(std::format("duplicate symbol definition: {}", function_name));
                }
                else {
                    stdext::debug("Linker: function '{}' already known, reusing global_index={}", function_name, global_index);
                }

                local_to_global[index] = global_index;
            }
        }

        stdext::debug("Linker: rewriting {} relocation(s)", object->header->reloc_table_count);

        // Rebase and patch every relocation from this object: shift its offset
        // into the merged function_data blob, then rewrite the instruction's
        // source operand from a local index into the correct global index
        // (function or constant table, depending on reloc type).
        for (uint32_t index = 0; index < object->header->reloc_table_count; index++) {
            auto reloc_info = object->relocs[index];

            reloc_info.offset += payload_offset;

            auto* instruction = reinterpret_cast<Instruction*>(&context.builder.function_data[reloc_info.offset]);

            if (reloc_info.type == RelocType::Function) {
                stdext::debug("Linker: patching function reloc at offset {} (local {} -> global {})", reloc_info.offset, static_cast<int>(instruction->source), local_to_global[instruction->source]);

                instruction->source = local_to_global[instruction->source];
            }
            else if (reloc_info.type == RelocType::Constant) {
                stdext::debug("Linker: patching constant reloc at offset {} (local {} -> global {})", reloc_info.offset, static_cast<int>(instruction->source), context.constant_references[instruction->source]);

                instruction->source = context.constant_references[instruction->source];
            }

            context.builder.relocations.push_back(reloc_info);
        }

        stdext::debug("Linker: rewriting {} local table entry/entries", object->header->local_table_count);

        // Rewrite each local-table entry's symbol reference to point at the
        // global function index, then append it to the builder's local table.
        for (uint32_t index = 0; index < object->header->local_table_count; index++) {
            auto local_info = object->locals[index];

            local_info.symbol = local_to_global[local_info.symbol];

            context.builder.locals.push_back(local_info);
        }

        stdext::debug("Linker: rewriting {} source table entry/entries", object->header->source_table_count);

        // Same rebasing as above, but for the source-map table (used to map
        // bytecode back to original source locations).
        for (uint32_t index = 0; index < object->header->source_table_count; index++) {
            auto source_info = object->sources[index];

            source_info.symbol = local_to_global[source_info.symbol];

            context.builder.sources.push_back(source_info);
        }
    }

    inline auto prepareObject(Image::ImageView* object) {
        stdext::debug("Linker: preparing object at {}", static_cast<const void*>(object));

        auto prepared = PreparedObject();

        auto symbols_start = object->symbol_data;
        auto symbols_end = symbols_start + object->header->symbols_data_size;

        // Symbol names are stored back-to-back as NUL-terminated strings, so we
        // walk the buffer by jumping strlen(name)+1 bytes at a time.
        for (auto symbol_name = symbols_start; symbol_name < symbols_end;) {
            auto symbol_length = strlen(symbol_name) + 1;

            prepared.symbols.emplace_back(symbol_name, symbol_length);
            symbol_name += symbol_length;
        }

        stdext::debug("Linker: found {} symbol(s) in object", prepared.symbols.size());

        prepared.constants.reserve(object->header->constant_table_count);

        // Hash every constant up front so consolidation later can dedup by hash
        // instead of doing a byte-for-byte comparison against every known constant.
        for (uint32_t index = 0; index < object->header->constant_table_count; index++) {
            auto& constant_info = object->constants[index];
            auto* constant_bytes = &object->constant_data[constant_info.offset];
            auto constant_hash = stdext::crypto::hash::fnv(constant_bytes, constant_info.length);

            prepared.constants.emplace_back(constant_info.type, constant_hash, constant_info.length, constant_bytes);
        }

        stdext::debug("Linker: hashed {} constant(s) in object", prepared.constants.size());

        return prepared;
    }

    inline auto prepareObjects(const std::vector<Image::ImageView*>& objects) {
        stdext::debug("Linker: preparing {} object(s) in parallel", objects.size());

        auto thread_pool = stdext::thread_pool();
        auto thread_workers = std::thread::hardware_concurrency();
        auto prepared_objects = std::vector<PreparedObject>(objects.size());

        for (size_t index = 0; index < objects.size(); index++) {
            thread_pool.enqueue([&objects, &prepared_objects, index]() {
                prepared_objects[index] = prepareObject(objects[index]);
            });
        }

        thread_pool.start(thread_workers);
        thread_pool.join();

        stdext::debug("Linker: finished preparing {} object(s)", objects.size());

        return prepared_objects;
    }

    inline auto loadModule(const stdext::fs::path& filepath) {
        auto file_path = stdext::fs::sanitize_posix(filepath);

        stdext::debug("Linker: loading module '{}'", file_path);

        try {
            return stdext::make_safe(Image::LoadModule(file_path), Image::ReleaseModule);
        }
        catch (const Image::ReaderError& error) {
            throw LinkError(std::format("{}: {}", file_path, error.what()));
        }
    }

    Image::ImageContext LinkObjects(const std::vector<Image::ImageView*>& objects) {
        stdext::debug("Linker: linking {} object(s)", objects.size());

        auto builder = Image::ImageContext();
        auto context = LinkContext(objects, builder);

        // Preparation stage (parallel, per object): computes symbol names and
        // constant hashes without touching any shared state.
        auto prepared_objects = prepareObjects(objects);

        // Consolidation stage (single-thread): dedups symbols/constants against
        // global state and writes into the builder. Order-dependent, so it stays
        // sequential.
        for (size_t index = 0; index < context.objects.size(); index++) {
            stdext::debug("Linker: consolidating object {} of {}", index + 1, context.objects.size());

            consolidateSymbols(context, prepared_objects[index]);
            consolidateConstants(context, prepared_objects[index]);
            processFunctions(context, context.objects[index]);
        }

        stdext::debug("Linker: linking complete, {} function(s), {} constant(s), {} symbol byte(s)", builder.functions.size(), builder.constants.size(), builder.symbol_data.size());

        return builder;
    }

    Image::ImageContext LinkObjects(const std::vector<stdext::fs::path>& objects) {
        stdext::debug("Linker: linking {} object file(s) from disk", objects.size());

        auto handles = std::vector<SafeImageView>();
        auto views = std::vector<Image::ImageView*>(objects.size());

        handles.reserve(objects.size());

        // Pre-fill with empty safe-handles so each parallel task below can
        // assign into its own slot without resizing the vector concurrently.
        for (size_t index = 0; index < objects.size(); index++) {
            handles.push_back(stdext::make_safe<Image::ImageView>(nullptr, Image::ReleaseModule));
        }

        auto thread_pool = stdext::thread_pool();
        auto thread_workers = std::thread::hardware_concurrency();
        auto thread_errors = std::vector<std::exception_ptr>(thread_workers);

        stdext::debug("Linker: loading {} object file(s) in parallel", objects.size());

        for (size_t index = 0; index < objects.size(); index++) {
            thread_pool.enqueue([&objects, &handles, &views, index]() {
                handles[index] = loadModule(objects[index]);
                views[index] = handles[index].get();
            });
        }

        thread_pool.set_error_handler([&thread_pool, &thread_errors](int index, auto error) {
            thread_errors[index] = error;
            thread_pool.clear();
        });

        thread_pool.start(thread_workers);
        thread_pool.join();

        for (auto& error : thread_errors) {
            if (error) {
                std::rethrow_exception(error);
            }
        }

        stdext::debug("Linker: finished loading object file(s), proceeding to link");

        return LinkObjects(views);
    }

    Image::ImageContext LinkObjects(const stdext::fs::path& directory_path) {
        stdext::debug("Linker: scanning directory '{}' for object files", directory_path.generic_string());

        auto objects = std::vector<stdext::fs::path>();

        for (const auto& entry : stdext::fs::directory_iterator(directory_path)) {
            if (entry.is_regular_file()) {
                objects.push_back(entry);

                stdext::debug("Linker: found object file '{}'", entry.path().generic_string());
            }
        }

        stdext::debug("Linker: found {} object file(s) in directory", objects.size());

        return LinkObjects(objects);
    }
}
