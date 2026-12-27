#pragma once

#include <composia/Shadcn.hpp>
#include <composia/List.hpp>

namespace composia::shadcn::detail {

bool auto_hide_scrollbars() noexcept;

controls::List::RowRenderer rows(const controls::List&, const Theme&, controls::List* view = nullptr,
                                 controls::Picker* picker = nullptr);
}
