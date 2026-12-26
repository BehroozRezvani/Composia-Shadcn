# Composia Shadcn

A native [shadcn/ui](https://ui.shadcn.com/) theme for
[Composia](https://github.com/BehroozRezvani/Composia) on Windows.
It uses the New York style and Neutral palette, with Geist when installed
and Segoe UI otherwise.

## Installation

Place this checkout beside your app. After setting up Composia and creating
your app target, add these lines to `CMakeLists.txt`.

```cmake
add_subdirectory(../Composia-Shadcn shadcn)
target_link_libraries(my_app PRIVATE Composia::Shadcn)
```

The theme uses your `Composia::Controls` target or installed SDK. If neither
is available it fetches [Composia 0.4 at c86c4fb](https://github.com/BehroozRezvani/Composia/commit/c86c4fb13c2dfaf2e7d8ed9659dd6233b9cf91e5).
Use c86c4fb or later. If CMake finds an older SDK, update it first.

For a new app, put `wil` and `cppwinrt` in your vcpkg dependencies and use
the build command below. Add the theme before creating your executable so
the Composia manifest is available.

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_subdirectory(../Composia-Shadcn shadcn)
add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::Shadcn)
```

[Install with vcpkg](ports/README.md)

## Usage

Style the window before showing it, then set individual variants. Keep the
connection alive to follow Windows appearance changes.

```cpp
#include <composia/Shadcn.hpp>

namespace ui = composia::shadcn;

auto style = [&](const composia::Appearance& appearance) {
    ui::Theme theme{appearance};
    theme.apply(window);
    theme.apply(*cancel, ui::ButtonStyle::outline);
    theme.apply(*sync, ui::ToggleStyle::toggleSwitch);
};
style(app.appearance());
auto follow = app.on_appearance_changed(style);
```

Use `theme.apply_tree(*panel)` for a subtree. Apply the theme directly to
controls added later, context menus and suggestion controllers. Pass a
[ColorScheme](include/composia/Shadcn.hpp) as the second argument to `Theme`
to customize colors. Windows high contrast takes priority.

## Gallery

Use [Composia’s Windows toolchain](https://github.com/BehroozRezvani/Composia#requirements).
From this directory in an x64 Visual Studio developer PowerShell with
`VCPKG_ROOT` set, run

```powershell
cmake -S . -B out/build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build out/build
ctest --test-dir out/build --output-on-failure
./out/build/shadcn-gallery.exe
```

The [gallery](gallery/main.cpp) keeps settings and tasks in memory. Switch
appearance, drag the backup switch or try indeterminate progress. Optional
`COMPOSIA_SHADCN_DESKTOP_TESTS` open popup windows and should run on an
isolated desktop.

[MIT License](LICENSE)
