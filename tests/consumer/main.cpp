#include <composia/Shadcn.hpp>

int main() {
    composia::controls::Button button{L"Save", [] {}};
    const composia::shadcn::Theme theme{composia::Appearance{.dark = true}};
    theme.apply(button, composia::shadcn::ButtonStyle::primary);
    return button.tokens() == theme.tokens() ? 0 : 1;
}
