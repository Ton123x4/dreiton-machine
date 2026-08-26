#pragma once

#include "dreiton_runtime.h"

struct DebugConfig {
    const char* server_host;
    short server_port;
};

// Opens a debug transport server on debug_config.host:port, waits for a
// client connection, then loops receiving and dispatching debug commands
// against the given VM context/module. Blocks until the connection ends.
int startServer(const DebugConfig& debug_config, DreitonContext* context, DreitonModule* module);
