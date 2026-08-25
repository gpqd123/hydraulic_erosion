# Hydraulic Erosion

A droplet-based hydraulic erosion simulator with a CPU implementation, Vulkan 1.3 renderer, and CPU/GPU benchmarks.

## Requirements

- Windows 10/11
- Visual Studio 2022 with C++ support
- CMake 3.25+
- Vulkan SDK

## Build

Run from PowerShell in the project root:

```powershell
cmake --preset vs2022
cmake --build --preset vs2022-debug
```

## Run

```powershell
.\build\vs2022\runtime\bin\Debug\hydraulic_erosion.exe
```

## Test

```powershell
ctest --preset vs2022-debug-tests
```

## Benchmarks

```powershell
.\build\vs2022\runtime\bin\Debug\erosion_cpu_benchmark.exe --help
.\build\vs2022\runtime\bin\Debug\erosion_gpu_benchmark.exe --help
```

Use a Release build for performance measurements:

```powershell
cmake --build --preset vs2022-release
```

## Structure

- `src/`: simulation and renderer
- `shaders/`: Vulkan shaders
- `shared/`: shared Vulkan utilities
- `benchmarks/`: benchmark targets
- `third_party/`: dependencies
