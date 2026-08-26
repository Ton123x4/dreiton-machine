#include "launcher.h"

#include "dreiton_internals.h"
#include "dreiton_runtime.h"

#include <stdext/console.hpp>
#include <stdext/filesystem.hpp>
#include <stdext/logger.hpp>
#include <stdext/memory.hpp>
#include <stdext/time.hpp>
#include <stdext_sys.h>

#include <format>
#include <stdexcept>


int dreiton_print_message(DreitonContext* context, DreitonModule* module) {
    auto message = Dreiton_PopData(context, module);

    if (message == nullptr) {
        return false;
    }

    stdext::info("{}", message);
    return true;
}

int startApplication(DreitonContext* context, DreitonModule* module) {
    auto result = Dreiton_Execute(context, module);

    if (!result) {
        Dreiton_PrintStopReason(context, module);
        return 1;
    }

    return 0;
}

int startLauncher(const LauncherConfig& config) {
    auto module = stdext::make_safe(Dreiton_LoadModule(config.module_file), Dreiton_ReleaseModule);

    if (module == nullptr) {
        throw std::runtime_error(std::format("Failed to load module file: {}", config.module_file));
    }

    auto entrypoint = Dreiton_GetLocalFunction(module.get(), config.entrypoint);

    if (entrypoint == nullptr) {
        throw std::runtime_error(std::format("Function '{}' not found", config.entrypoint));
    }

    auto context = stdext::make_safe(Dreiton_CreateContext(), Dreiton_ReleaseContext);

    Dreiton_RegisterFunction(context.get(), "print_message", dreiton_print_message);

    if (!Dreiton_InitCallStack(context.get(), config.call_stack)) {
        throw std::runtime_error(std::format("Failed to initialize call stack (size: {})", config.call_stack));
    }

    if (!Dreiton_InitRegisterStack(context.get(), config.register_stack)) {
        throw std::runtime_error(std::format("Failed to initialize register stack (size: {})", config.register_stack));
    }

    if (!Dreiton_CreateFrame(context.get(), module.get(), entrypoint)) {
        throw std::runtime_error(std::format("Failed to create initial frame for function '{}'", config.entrypoint));
    }

#ifdef DREITON_INSPECT_BUILD
    return startServer(config, context.get(), module.get());
#else
    return startApplication(context.get(), module.get());
#endif
}
