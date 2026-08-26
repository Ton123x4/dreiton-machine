# How to Build Dreiton

Dreiton uses **Forge Build Tool** as its build system and **stdext** as a C++20 library dependency.

Before building the project, `stdext` must be linked using `forge-link`.

On Windows:

```cmd
forge-link stdext %FORGE_HOME%
```

On Unix-like systems:

```sh
forge-link stdext $FORGE_HOME
```

# Building

After linking `stdext`, run:

```sh
forge build -J 5
```

The `-J 5` option tells Forge to use 5 build workers.

The build output will be generated in:

```text
.forge/debug/
```

For an optimized release build:

```sh
forge build -J 5 --release
```

The output will be generated in:

```text
.forge/release/
```

For an optimized preview build:

```sh
forge build -J 5 --preview
```

The output will be generated in:

```text
.forge/preview/
```

# Runtime Library

The `dreiton-launch` and `dreiton-inspect` executables require the Dreiton runtime library.

The runtime library is generated in the `lib` directory, while the executables are placed in `bin`. On Windows, `dreiton-runtime.dll` and `dreiton-iruntime.dll` must be available to the executable.

For example, for a debug build:

```text
.forge/debug/
├── bin/
│   ├── dreiton-launch.exe
│   └── dreiton-inspect.exe
└── lib/
    └── dreiton-iruntime.dll
    └── dreiton-runtime.dll
```

Before running `dreiton-launch` or `dreiton-inspect` on Windows, make sure the `lib` directory is available through the `PATH` environment variable, or place the required DLL alongside the executable.
