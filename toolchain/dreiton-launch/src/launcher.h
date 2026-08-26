#pragma once

#include "dreiton_runtime.h"
#include "debug_server.h"

#include <cstdint>
#include <vector>

struct LauncherConfig : DebugConfig {
    int32_t call_stack;
    int32_t register_stack;
    const char* module_file;
    const char* entrypoint;
    std::vector<char*> arguments;
};

// Sets up VM context (call stack, register stack, libraries, initial frame)
// and either runs the module directly or hands off to the debug server,
// depending on config.debug_mode. Throws std::runtime_error on setup failure.
int startLauncher(const LauncherConfig& config);

// Runs the module to completion without any debug server attached.
// Prints the stack trace on failure.
int startApplication(DreitonContext* context, DreitonModule* module);
