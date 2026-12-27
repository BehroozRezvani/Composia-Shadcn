#include "Drawing.hpp"
#include <composia/Controls.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/Text.hpp>

namespace composia::shadcn {

void Theme::apply(Text& text, TextStyle style) const {
    auto look = text.style();
    const float size = style == TextStyle::headline ? 30 : style == TextStyle::title ? 18 :
                       style == TextStyle::body ? 16 : 14;
    look.family = detail::font_family();
    look.fontSize = size * tokens_.fontSize / 14;
    look.weight = style == TextStyle::headline || style == TextStyle::title ? DWRITE_FONT_WEIGHT_SEMI_BOLD :
                  style == TextStyle::label ? DWRITE_FONT_WEIGHT_MEDIUM : DWRITE_FONT_WEIGHT_NORMAL;
    look.foreground = style == TextStyle::muted ? colors_.mutedForeground : colors_.foreground;
    text.set_style(std::move(look));
}

void Theme::apply_tree(Element& root) const {
    namespace ui = controls;
    if (auto* button = dynamic_cast<ui::Button*>(&root)) { apply(*button); }
    else if (auto* toggle = dynamic_cast<ui::Toggle*>(&root)) { apply(*toggle); }
    else if (auto* group = dynamic_cast<ui::RadioGroup*>(&root)) { apply(*group); return; }
    else if (auto* slider = dynamic_cast<ui::Slider*>(&root)) { apply(*slider); }
    else if (auto* progress = dynamic_cast<ui::Progress*>(&root)) { apply(*progress); }
    else if (auto* splitter = dynamic_cast<ui::Splitter*>(&root)) { apply(*splitter); }
    else if (auto* editor = dynamic_cast<TextBox*>(&root)) { apply(*editor); }
    else if (auto* label = dynamic_cast<Text*>(&root)) { apply(*label); }
    else if (auto* picker = dynamic_cast<ui::Picker*>(&root)) { apply(*picker); }
    else if (auto* list = dynamic_cast<ui::List*>(&root)) {
        // Realized rows are transient. The row renderer also covers future rows.
        apply(*list);
        return;
    }
    else if (auto* view = dynamic_cast<ui::ScrollView*>(&root)) { apply(*view); }

    const bool host = dynamic_cast<ui::PopupHost*>(&root) != nullptr;
    for (auto& child : root.children()) {
        apply_tree(*child);
        // A PopupHost's remaining child is an open picker's private layer.
        if (host) { break; }
    }
}

void Theme::apply(ElementWindow& window) const {
    window.elements().set_background(colors_.background);
    if (window.top_level()) { window.set_dark_title_bar(dark_ && !contrast_); }
    window.set_dark_tooltips(dark_ && !contrast_);
    apply_tree(window.elements().root());
}

} // namespace composia::shadcn
