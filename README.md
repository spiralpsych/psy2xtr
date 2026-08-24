# psy2xtr

A tool for extracting, inspecting, rebuilding, and comparing PaRappa the Rapper 2 `.xtr` files.

```
psy2xtr - By spiralpsych, originally made by zungle

Usage:
  psy2xtr info <input.xtr>
  psy2xtr extract <input.xtr> <output_dir> [--force]
  psy2xtr build <input_dir> <output.xtr> [--force]
  psy2xtr compare <first.xtr> <second.xtr>
```

## Build

Requirements:

- CMake 3.16+
- A C++17 compiler

```sh
cmake -S . -B build
cmake --build build --config Release
