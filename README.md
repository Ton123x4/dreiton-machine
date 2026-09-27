<img src="./assets/driver.png" alt="Dreiton Module" width="150px">

# The Dreiton Project

**Dreiton** is a personal hobby and experimental project. It is a register machine focused on being a stable, lightweight, and extensible platform, designed so that its opcodes never need to change over time. Instead of continuously growing the core of the VM, Dreiton grows through APIs provided by the host.

Dreiton is not currently a primary focus of development, and there are no current plans for further development. The project remains available as a reference and as an example of an experimental project developed for personal use.

## Philosophy

The Dreiton core is designed to remain small and stable. Additional features, APIs, integrations, and host-specific functionality are provided by the host rather than being built directly into the VM.

Dreiton uses a **register window** architecture for its virtual machine, inspired by the register-based design of the **Lua VM**. This provides a compact execution model while allowing the VM to efficiently manage registers across function calls and execution frames.

When an assembly program calls an external function that is not implemented inside its `.kit` module, the runtime looks for that function in the table of APIs registered by the host. This allows the host to provide functionality to Dreiton while maintaining a clear boundary between the VM and the host environment.

The `.kit` format is inspired by **WebAssembly modules**. A `.kit` file acts as a self-contained container for an application: it contains the executable module and its associated data within an isolated execution environment. The module represents the application itself, while the VM provides the sandbox in which it runs.

The host provides and registers APIs during the **bootloader process**, while the VM is being configured. The host is responsible for implementing the functions exposed to the VM. The bytecode itself has no mechanism for loading or selecting APIs. This allows the host to decide exactly which functionality is available to each VM instance.

## Sandbox and Security

* Dreiton runs in a sandbox with no direct memory access from bytecode.
* A bytecode verifier checks the module before execution and rejects unsafe or invalid bytecode.
* APIs are registered exclusively by the host during the **bootloader** process, when the VM is being configured.
* Bytecode cannot load APIs or otherwise control which host functions are available.
* The host controls which functions are registered and exposed to the VM.
* This allows the host to restrict access to functionality outside the VM sandbox.
* Dreiton uses signed integers exclusively. Unsigned integer types are intentionally not part of the VM's instruction set.

## Toolchain

* **dreiton-asm** — the assembler
* **dreiton-link** — the linker
* **dreiton-dump** — the module dump utility
* **dreiton-debug** — the debugger CLI client
* **dreiton-launch** — the main launcher, focused on performance
* **dreiton-inspect** — the launcher focused on debugging, trading performance for additional instrumentation

## Static Libraries

Dreiton also provides static libraries for building complete programming languages on top of the VM.

* **dreiton-builder** — a library that provides APIs for generating Dreiton Assembly and can be used as a code generation backend. It is inspired by LLVM IR, but does not perform optimizations; code is generated directly. It depends on other libraries from the Dreiton ecosystem, such as `dreiton-assembler` and `dreiton-image`.

## How to Build

Dreiton is built using **Forge**, a C++ build tool designed to simplify the development and distribution of C++ projects.

Forge includes **stdext**, a C++20 library that provides additional utilities used throughout the Dreiton project.

For detailed build instructions, [`check out this link`](./docs/how-to-build.md).

## Origin of the Name

The name **Dreiton** is inspired by one of my favorite Minecraft songs, [Dreiton](https://www.youtube.com/watch?v=VRYs-QfdToc).

## License

This project is licensed under the **BSD 3-Clause License**. See the [license file](license.txt) in the root of the repository for more details.
