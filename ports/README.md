# Install with vcpkg

The overlay builds this checkout and its pinned Composia 0.4 SDK for Windows
x64. Put this overlay first if another port also provides Composia.
For an app that builds Composia from source, follow the
[source instructions](../README.md#installation).

Add `composia-shadcn` to your app's `vcpkg.json` dependencies.

```json
{ "dependencies": ["composia-shadcn"] }
```

Use the static runtime and link the installed target.

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

find_package(ComposiaShadcn 0.1 CONFIG REQUIRED)
add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::Shadcn)
```

From the app directory, with the theme checkout beside it, run these commands
in an x64 Visual Studio developer PowerShell.

```powershell
cmake -S . -B build -G "Ninja Multi-Config" -DCMAKE_CXX_COMPILER=clang-cl `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  "-DVCPKG_OVERLAY_PORTS=$PWD/../Composia-Shadcn/ports" -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build --config Release
```

vcpkg caches builds by port metadata. For local theme development, use
`add_subdirectory` so source edits trigger a rebuild.
