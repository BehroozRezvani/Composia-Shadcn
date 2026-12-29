# Composia Shadcn

A native [shadcn/ui](https://ui.shadcn.com/) theme for
[Composia](https://github.com/BehroozRezvani/Composia) on Windows.
It uses the New York style and Neutral palette, with Geist when installed
and Segoe UI otherwise.

## Installation

In an existing Composia app, add this after `add_executable`. Replace
`my_app` with your target name.

```cmake
include(FetchContent)

FetchContent_Declare(ComposiaShadcn
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-Shadcn.git
    GIT_TAG v0.1.3)
FetchContent_MakeAvailable(ComposiaShadcn)

target_link_libraries(my_app PRIVATE Composia::Shadcn)
```

The theme requires Composia 0.4. CMake reuses your `Composia::Controls` target
or installed SDK and fetches a tested revision if neither is available.
If you use a prebuilt theme, rebuild it when you change the Composia SDK.

<details>
<summary>Starting a new app</summary>

Use [Composia's Windows toolchain](https://github.com/BehroozRezvani/Composia#requirements).
Save the [usage example](#usage) as `main.cpp` and put these files beside it.

`vcpkg.json`

```json
{ "dependencies": ["wil", "cppwinrt"] }
```

`CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(ComposiaShadcn
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-Shadcn.git
    GIT_TAG v0.1.3)
FetchContent_MakeAvailable(ComposiaShadcn)

add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::Shadcn)
```

From an x64 Visual Studio developer PowerShell with `VCPKG_ROOT` set to your
vcpkg checkout, run

```powershell
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build
./build/my_app.exe
```

</details>

[Install with vcpkg](ports/README.md)

## Usage

Apply the theme to the window first, then set individual control styles.
Keep the connection alive to follow Windows appearance changes.

```cpp
#include <composia/Application.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/Shadcn.hpp>
#include <memory>

namespace look = composia::shadcn;

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int show) {
    using namespace composia;
    Application app;
    auto sync = std::make_shared<controls::Toggle>(L"Automatic sync");
    auto panel = std::make_shared<Element>(ElementLayout{
        .kind = ElementLayout::Kind::stack, .padding = layout::Insets::all(20)});
    panel->add(sync);
    ElementWindow window(app, L"Settings", 320, 160, panel);

    auto style = [&](const Appearance& appearance) {
        look::Theme theme{appearance};
        theme.apply(window);
        theme.apply(*sync, look::ToggleStyle::toggleSwitch);
    };
    style(app.appearance());
    auto follow = app.on_appearance_changed(style);
    window.show(show);
    return app.run();
}
```

Use `theme.apply_tree(*panel)` for a subtree. Style controls added later,
context menus and suggestion controllers directly with `theme.apply`.
Pass a [color scheme](include/composia/Shadcn.hpp) as the second argument
to `Theme` to customize the Neutral palette. Windows contrast colors take
priority.

Set custom text box sizes after applying the theme. For suggestions,
pass a row height that accommodates the Windows text size.

Context menus measure labels and shortcuts when opened. With an SDK
that predates `ContextMenu::set_measure`, size menus in the app.

For focus cues above opaque content, use a Composia SDK with
`ScrollView::set_overlay_renderer` and a second renderer in
`List::set_row_renderer`. With older SDKs, leave the edges of rows clear
and do the same for the viewport when no scrollbar is visible.

Progress rings request at least 24 DIPs. To use a smaller ring, call
`set_label_measure({})` on the control after applying the theme.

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
