#pragma once

// Starts an interactive debug client REPL, connecting to a running
// Dreiton debug server at server_host:server_port. Reads commands from
// the prompt, dispatches them to the server, and prints responses.
// Blocks until the user exits or the connection is lost.
void startDebugger(const char* server_host, short server_port);
