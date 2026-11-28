# SoftwareRenderer

[![CI](https://github.com/juweid/SoftwareRenderer/actions/workflows/ci.yml/badge.svg)](https://github.com/juweid/SoftwareRenderer/actions/workflows/ci.yml)

A cross-platform C++20 CPU 3D software renderer with a programmable shader pipeline and multithreaded rasterization.

## Features

- **Programmable pipeline:** Custom vertex, geometry, and fragment shaders with typed vertex attribute buffers.
- **Rasterizer:** Multithreaded triangle rasterization (`ThreadPool`), perspective-correct attribute interpolation, near-plane clipping, backface culling, wireframe mode, and Z-buffering.
- **Pluggable surfaces:** `sr::RenderSurface` interface with `sr::PixelWindowSurface` (real-time OpenGL/GLFW window output) and `sr::MemoryRenderSurface` (headless rendering & testing).
- **Model loading:** Built-in Wavefront `.obj` loader with sample meshes in `examples/assets/`.

## Requirements

- C++20 compiler (MSVC, GCC, Clang, or AppleClang)
- CMake 3.16+ (3.21+ for `CMakePresets.json`)
- **Linux only:** X11 and OpenGL development headers (`libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`)

Dependencies (`glm`, `PixelWindow`, and `GoogleTest`) are fetched automatically via CMake `FetchContent`.

## Build & Run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DSR_BUILD_TESTS=ON
cmake --build build --config Release --parallel
```

Or using presets (`cmake --list-presets`):

```bash
cmake --preset unix-release -DSR_BUILD_TESTS=ON      # Linux / macOS
cmake --build --preset unix-release
```

### Run the example

```bash
# Default model (dragon.obj)
./build/examples/srExample                           # Linux / macOS
.\build\examples\Release\srExample.exe               # Windows

# Custom .obj file
./build/examples/srExample examples/assets/teapot.obj
```

### Run unit tests

```bash
ctest --test-dir build -C Release --output-on-failure
```

## CMake Options

| Option | Default | Description |
| --- | --- | --- |
| `SR_BUILD_EXAMPLES` | `ON` | Build the `srExample` demo application |
| `SR_BUILD_TESTS` | `OFF` | Fetch GoogleTest and build unit tests |
