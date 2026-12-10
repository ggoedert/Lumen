# Lumen

**Lumen** is an experimental game engine built around a component-based architecture for flexible scene management. It currently targets the Windows NT 10 family with DirectX support, with future plans for cross-platform portability.

**Project Home:** [github.com/ggoedert/Lumen](https://github.com/ggoedert/Lumen)

## Disclaimer

This is a personal, work-in-progress project developed for fun and experimentation. It’s provided *as is*, without any guarantees of completeness, stability, or fitness for a particular purpose. Use it at your own risk and feel free to explore, learn, or build upon it.

## Getting Started

Lumen is developed with **Visual Studio 2026 Community Edition** and the *Desktop development with C++* workload. Its two prebuilt dependencies, DirectXTK12 and Jolt Physics, are built once per checkout before Lumen itself can be built.

1. Clone the repository with its submodules:

   ```powershell
   git clone --recurse-submodules https://github.com/ggoedert/Lumen.git
   ```

   In a clone made without them, run `git submodule update --init --recursive` from its root.

2. Build **DirectXTK12**: open `External/Windows/NT10/DirectXTK12/DirectXTK_Desktop_2022_Win10.sln` and build `Debug` and `Release` for `x64` and `x86`. It uses the v143 toolset, so the *MSVC v143 (VS 2022) build tools* component must be installed. The libraries go to `Bin/Desktop_2022_Win10/<Platform>/<Configuration>/` in that folder.

3. Build **Jolt Physics**. Lumen links it as a prebuilt `Jolt.lib` that Jolt's own CMake project makes. Open *Developer PowerShell for VS 2026*, which has CMake on its path, go to `External/JoltPhysics/Build` and run:

   ```powershell
   $joltOptions = @(
       '-DUSE_STATIC_MSVC_RUNTIME_LIBRARY=OFF', '-DINTERPROCEDURAL_OPTIMIZATION=OFF', '-DFLOATING_POINT_EXCEPTIONS_ENABLED=OFF',
       '-DDEBUG_RENDERER_IN_DEBUG_AND_RELEASE=OFF', '-DPROFILER_IN_DEBUG_AND_RELEASE=OFF', '-DENABLE_OBJECT_STREAM=OFF', '-DUSE_ASSERTS=OFF',
       '-DJPH_USE_DX12=OFF', '-DJPH_USE_VK=OFF', '-DJPH_USE_MTL=OFF', '-DJPH_USE_CPU_COMPUTE=OFF', '-DENABLE_INSTALL=OFF',
       '-DTARGET_UNIT_TESTS=OFF', '-DTARGET_HELLO_WORLD=OFF', '-DTARGET_PERFORMANCE_TEST=OFF', '-DTARGET_SAMPLES=OFF', '-DTARGET_VIEWER=OFF',
       '-DUSE_AVX=OFF', '-DUSE_AVX2=OFF', '-DUSE_AVX512=OFF', '-DUSE_LZCNT=OFF', '-DUSE_TZCNT=OFF', '-DUSE_F16C=OFF', '-DUSE_FMADD=OFF')
   cmake -S . -B VS2026_Lumen_x64 -G "Visual Studio 18 2026" -A x64 @joltOptions
   cmake -S . -B VS2026_Lumen_Win32 -G "Visual Studio 18 2026" -A Win32 @joltOptions -DUSE_SSE4_1=OFF -DUSE_SSE4_2=OFF
   foreach ($platform in 'x64', 'Win32') { foreach ($config in 'Debug', 'Release') { cmake --build "VS2026_Lumen_$platform" --target Jolt --config $config } }
   ```

   This makes `VS2026_Lumen_<Platform>/<Configuration>/Jolt.lib`. Jolt's `.gitignore` ignores these folders, so they never show up as changes. The options must match the defines `Engine/Include/lJoltLib.h` sets: the dynamic runtime, 16-bit object layers, SSE4.2 on x64 and no AVX. If the two differ, Lumen stops at startup with a Jolt version mismatch.

4. Open `Sandbox/Windows/NT10/Sandbox.slnx`, pick a configuration and build. The debugger runs the app from the `Sandbox` folder. Run an editor configuration (`Debug Editor` or `Release Editor`) once before `Debug` or `Release`: the game builds load the assets the editor prepares.

## Help

If you have questions, suggestions, or feedback, feel free to open an issue.

## Author

Gustavo Goedert

## License

This project is licensed under the Apache-2.0 License, see the LICENSE file for details.
