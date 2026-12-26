#pragma once

#include <composia/Shadcn.hpp>
#include <composia/List.hpp>

namespace composia::shadcn::detail {
controls::List::RowRenderer rows(const controls::List&, const Theme&, controls::List* view = nullptr,
                                 controls::Picker* picker = nullptr);
}
