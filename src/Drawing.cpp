#include "Drawing.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace composia::shadcn::detail {
const wchar_t* font_family() {
    static const bool geist = [] {
        wil::com_ptr<IDWriteFactory> factory;
        THROW_IF_FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(factory.put())));
        wil::com_ptr<IDWriteFontCollection> fonts;
        THROW_IF_FAILED(factory->GetSystemFontCollection(fonts.put()));
        UINT32 index;
        BOOL found;
        THROW_IF_FAILED(fonts->FindFamilyName(L"Geist", &index, &found));
        return found != FALSE;
    }();
    return geist ? L"Geist" : L"Segoe UI";
}

namespace {
D2D1_ROUNDED_RECT rounded(Rect r, float radius, float inset = 0) {
    radius = std::max(0.f, std::min({radius, r.width / 2, r.height / 2}) - inset);
    return {{r.x + inset, r.y + inset, r.x + r.width - inset, r.y + r.height - inset}, radius, radius};
}
}

void Label::prepare(IDWriteFactory7* factory, std::wstring_view text, float fontSize, DWRITE_TEXT_ALIGNMENT alignment) {
    if (!layout_ || text_ != text || size_ != fontSize) {
        TextLayout next(factory, text, fontSize, weight_, font_family());
        auto* layout = next.layout().get();
        THROW_IF_FAILED(layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
        THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        THROW_IF_FAILED(layout->SetTextAlignment(alignment));
        wil::com_ptr<IDWriteInlineObject> ellipsis;
        THROW_IF_FAILED(factory->CreateEllipsisTrimmingSign(layout, ellipsis.put()));
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        THROW_IF_FAILED(layout->SetTrimming(&trimming, ellipsis.get()));
        text_ = text;
        size_ = fontSize;
        layout_ = std::move(next);
    }
}

layout::Size Label::measure(std::wstring_view text, float fontSize, DWRITE_TEXT_ALIGNMENT alignment) {
    if (text.empty()) { return {}; }
    if (!layout_ || text_ != text || size_ != fontSize) {
        wil::com_ptr<IDWriteFactory7> factory;
        THROW_IF_FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory7),
            reinterpret_cast<IUnknown**>(factory.put())));
        prepare(factory.get(), text, fontSize, alignment);
    }
    // Measure from the origin. Centering in an unbounded slot rounds away
    // fractional advances and can trim the last glyph at the requested width.
    auto* layout = layout_->layout().get();
    THROW_IF_FAILED(layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));
    THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR));
    constexpr float limit = std::numeric_limits<float>::max();
    layout_->resize(limit, limit);
    const auto m = layout_->metrics();
    return {std::ceil(m.widthIncludingTrailingWhitespace), std::ceil(m.height)};
}

std::shared_ptr<Label> Label::attach(controls::Control& control, float fontSize, float inset, float minHeight,
                                     DWRITE_TEXT_ALIGNMENT alignment, float minWidth) {
    auto label = std::make_shared<Label>(DWRITE_FONT_WEIGHT_MEDIUM);
    control.set_label_measure([label, fontSize, inset, minHeight, alignment, minWidth](std::wstring_view text) {
        if (text.empty()) { return layout::Size{std::max(minWidth, inset), minHeight}; }
        const auto size = label->measure(text, fontSize, alignment);
        return layout::Size{std::max(minWidth, size.width + inset), std::max(minHeight, size.height + 12)};
    });
    return label;
}

void Label::paint(ScopedSurfaceDraw& draw, std::wstring_view text, float fontSize, Rect r, Brush ink,
                  DWRITE_TEXT_ALIGNMENT alignment) {
    if (text.empty() || r.width <= 0 || r.height <= 0) { return; }
    prepare(draw.text_factory().get(), text, fontSize, alignment);
    auto* layout = layout_->layout().get();
    if (layout->GetTextAlignment() != alignment) { THROW_IF_FAILED(layout->SetTextAlignment(alignment)); }
    if (layout->GetParagraphAlignment() != DWRITE_PARAGRAPH_ALIGNMENT_CENTER) {
        THROW_IF_FAILED(layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
    }
    layout_->resize(r.width, r.height);
    auto* dc = draw.context().get();
    dc->PushAxisAlignedClip({r.x, r.y, r.x + r.width, r.y + r.height}, D2D1_ANTIALIAS_MODE_ALIASED);
    dc->DrawTextLayout({r.x, r.y}, layout_->layout().get(), ink, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    dc->PopAxisAlignedClip();
}

Brush Paint::text(bool onAccent) const {
    return brush(state.disabled ? t.disabled : onAccent ? t.accentForeground : t.foreground);
}

Brush Paint::accent() const {
    return brush(state.disabled ? t.disabled : t.accent);
}

void Paint::fill(Rect r, float radius, Brush color) const {
    if (r.width > 0 && r.height > 0) { draw.context()->FillRoundedRectangle(rounded(r, radius), color); }
}

void Paint::outline(Rect r, float radius, Brush color, float width) const {
    if (r.width > width && r.height > width) {
        draw.context()->DrawRoundedRectangle(rounded(r, radius, width / 2), color, width);
    }
}

void Paint::focus(Rect r, float radius) const {
    if (!state.focusVisible || state.disabled) { return; }
    // Element clips include the hit box. Keep the three-DIP ring inside it.
    outline(r, radius, brush(contrast ? t.background : t.focus, contrast ? 1.f : .5f), 3);
    outline(r, radius, brush(contrast ? t.foreground : t.focus), contrast ? 2.f : 1.f);
}

void Paint::field(Rect r, bool dark) const {
    const bool focused = state.focused && !state.disabled;
    fill(r, t.radius, dark && !contrast ? brush(colors.input, .3f) : brush(t.background));
    if (focused) {
        outline(r, t.radius, brush(contrast ? t.foreground : t.focus, contrast ? 1.f : .5f), 3);
    }
    const auto edge = state.disabled && contrast ? t.disabled : focused ? t.focus : t.border;
    outline(r, t.radius, brush(edge, state.disabled && !contrast ? .5f : 1.f));
}

} // namespace composia::shadcn::detail
