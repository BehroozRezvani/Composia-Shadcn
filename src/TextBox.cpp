#include "Drawing.hpp"
#include <composia/TextBox.hpp>
#include <d2d1effects.h>

namespace composia::shadcn {
namespace {
COLORREF color(std::uint32_t rgb) {
    return RGB(rgb >> 16, rgb >> 8, rgb);
}

// Rich Edit supplies the glyph coverage, including shaping, scrolling and password masking.
// Recolor plain glyphs without changing the document during paint.
void disabled_text(ScopedSurfaceDraw& draw, TextBox& editor, std::uint32_t color, bool contrast) {
    auto* dc = draw.context().get();
    const auto r = editor.bounds();
    auto layer = D2D1::LayerParameters1({0, 0, r.width, r.height});
    const bool rich = [](const auto& options) {
        if constexpr (requires { options.richText; }) { return options.richText; }
        return false;
    }(editor.options());
    // Tinting the entire alpha mask would turn images and highlights into blocks.
    if (rich) {
        // Retain full document contrast when the user has requested it.
        if (contrast) {
            editor.draw_text(draw);
            return;
        }
        layer.opacity = .5f;
        dc->PushLayer(layer, nullptr);
        const auto pop = wil::scope_exit([&] { dc->PopLayer(); });
        editor.draw_text(draw);
        return;
    }
    wil::com_ptr<ID2D1Effect> ink;
    THROW_IF_FAILED(dc->CreateEffect(CLSID_D2D1Flood, ink.put()));
    THROW_IF_FAILED(ink->SetValue(D2D1_FLOOD_PROP_COLOR, D2D1::ColorF(color)));
    dc->PushLayer(layer, nullptr);
    const auto pop = wil::scope_exit([&] { dc->PopLayer(); });
    editor.draw_text(draw);
    dc->DrawImage(ink.get(), D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_IN);
}
}

void Theme::apply(TextBox& box) const {
    auto t = tokens_;
    if (dark_ && !contrast_) { t.background = detail::mix(t.background, colors_.input, .3f); }
    auto options = box.options();
    options.fontFamily = detail::font_family();
    options.fontSize = tokens_.fontSize;
    options.padding = 8;
    options.foreground = color(tokens_.foreground);
    options.background = color(t.background);
    options.selectionColor = color(tokens_.accent);
    options.selectedTextColor = color(tokens_.accentForeground);
    options.placeholderColor = color(contrast_ ? tokens_.foreground : colors_.mutedForeground);
    box.set_style(options);
    box.set_painter([t, colors = colors_, contrast = contrast_, dark = dark_]
        (ScopedSurfaceDraw& draw, TextBox& editor) mutable {
        const auto s = controls::state_of(editor);
        const detail::Paint p{draw, t, s, colors, contrast};
        // Name is the automation label. Applications place visible labels above the field.
        p.field(detail::bounds(editor), dark);
        if (s.disabled) {
            disabled_text(draw, editor, t.disabled, contrast);
        } else {
            editor.draw_text(draw);
            editor.draw_caret(draw);
        }
    });
}

} // namespace composia::shadcn
