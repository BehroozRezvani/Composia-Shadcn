#pragma once

#include <composia/Shadcn.hpp>
#include <composia/List.hpp>
#include <utility>

namespace composia::shadcn::detail {

bool auto_hide_scrollbars() noexcept;

layout::Size measure_menu(const controls::List&, float fontSize);

struct RowPainters {
    controls::List::RowRenderer row, focus;
};
RowPainters rows(const controls::List&, const Theme&, controls::List* view = nullptr,
                 controls::Picker* picker = nullptr);
// Older 0.4 SDKs draw a row only behind its content.
void set_rows(auto& control, RowPainters painters) {
    if constexpr (requires { control.set_row_renderer(painters.row, painters.focus); }) {
        control.set_row_renderer(std::move(painters.row), std::move(painters.focus));
    } else {
        control.set_row_renderer([painters = std::move(painters)](auto&&... row) {
            painters.row(row...);
            painters.focus(row...);
        });
    }
}
}
