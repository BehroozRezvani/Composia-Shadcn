#include "Drawing.hpp"
#include "Motion.hpp"
#include "Rows.hpp"
#include <composia/Picker.hpp>
#include <dwmapi.h>
#include <algorithm>
#include <cmath>

namespace composia::shadcn {
namespace {
using namespace detail;

StyleTokens menu_tokens(const Theme& theme) {
    auto t = theme.tokens();
    t.background = theme.colors().popover;
    t.foreground = theme.colors().popoverForeground;
    t.border = theme.colors().border;
    return t;
}
}

void Theme::apply(controls::Picker& picker) const {
    const bool menu = picker.popup().role() == controls::ListRole::menu;
    picker.set_tokens(tokens_);
    auto label = menu ? Label::attach(picker, tokens_.fontSize, 48, 36)
                      : std::make_shared<Label>(DWRITE_FONT_WEIGHT_MEDIUM);
    if (!menu) {
        // The name is visible only while the selection is empty. Keep the
        // subscription for exactly as long as this measurement is installed.
        auto changed = std::make_shared<Connection>(picker.on_selection([&picker](auto) {
            picker.invalidate_measure();
        }));
        picker.set_label_measure([&picker, changed, label, font = tokens_.fontSize](std::wstring_view text) {
            const float placeholder = picker.selected() ? 0.f : label->measure(text, font).width + 48;
            return layout::Size{std::max(112 * font / 14, placeholder),
                                std::max(36.f, std::ceil(font * 20 / 14) + 12)};
        });
    }
    picker.set_renderer([&picker, label, menu, colors = colors_, contrast = contrast_, dark = dark_,
                         motion = Motion{animations_}, hover = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const auto r = bounds(c);
        const bool selected = !menu && picker.selected().has_value();
        const Paint p{draw, t, s, colors, contrast};
        auto f = motion.frame();
        const bool hot = !s.disabled && (s.hovered || s.pressed || picker.expanded());
        const float amount = hover.to(f, hot ? 1.f : 0.f);
        if (f.moving) { motion.request([&picker] { picker.invalidate(); }); }
        const bool highlight = contrast && hot;
        if (contrast) {
            p.fill(r, t.radius, p.brush(highlight ? t.accent : t.background));
        } else if (dark) {
            p.fill(r, t.radius, p.brush(t.border, .3f + .2f * amount));
        } else {
            p.fill(r, t.radius, p.brush(mix(t.background, t.hover, menu ? amount : amount * .45f)));
        }
        p.outline(r, t.radius, contrast ? p.text(highlight) : p.brush(t.border, s.disabled ? .5f : 1.f));
        const auto ink = s.disabled || contrast || menu || selected ? p.text(highlight) : p.brush(colors.mutedForeground);
        label->paint(draw, selected ? picker.selected_text() : c.name(), t.fontSize,
                     {12, 0, r.width - 44, r.height}, ink);
        const float x = r.width - 20, y = r.height / 2;
        auto arrow = contrast || s.disabled ? p.text(highlight) : p.brush(t.foreground, .5f);
        draw.context()->DrawLine({x - 4, y - 2}, {x + .5f, y + 2.5f}, arrow, 1.5f);
        draw.context()->DrawLine({x - .5f, y + 2.5f}, {x + 4, y - 2}, arrow, 1.5f);
        p.focus(r, t.radius);
    });

    const auto t = menu_tokens(*this);
    picker.set_popup_tokens(t);
    picker.set_popup_renderer({});
    set_rows(picker, rows(picker.popup(), *this, nullptr, &picker));
    picker.set_popup_presentation({
        .minimumRowHeight = 32 * t.fontSize / 14,
        .paintHost = [t, colors = colors_, contrast = contrast_](ScopedSurfaceDraw& draw, layout::Size size) {
            const Paint p{draw, t, {}, colors, contrast};
            Rect r{0, 0, size.width, size.height};
            p.fill(r, t.radius, p.brush(t.background));
            p.outline(r, t.radius, p.brush(t.border));
        },
        .prepareWindow = [t, animate = animations_](PopupWindow& window) {
            window.set_background(t.background);
            (void)window.set_backdrop(Window::Backdrop::none);
            const auto corners = DWMWCP_ROUND;
            (void)DwmSetWindowAttribute(window.hwnd(), DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
            const COLORREF border = RGB(t.border >> 16, t.border >> 8, t.border);
            (void)DwmSetWindowAttribute(window.hwnd(), DWMWA_BORDER_COLOR, &border, sizeof(border));
            auto& target = window.composition_target();
            const auto& canvas = target.canvas();
            canvas.StopAnimation(L"Opacity");
            canvas.Opacity(1);
            // The window can reopen with different colors and motion preferences.
            const auto red = static_cast<std::uint8_t>(t.background >> 16);
            const auto green = static_cast<std::uint8_t>(t.background >> 8);
            const auto blue = static_cast<std::uint8_t>(t.background);
            window.set_dark(.2126 * red + .7152 * green + .0722 * blue <= 127.5);
            if (animate || target.root().Parent()) { target.set_background({255, red, green, blue}); }
            if (animate) {
                auto fade = canvas.Compositor().CreateScalarKeyFrameAnimation();
                fade.InsertKeyFrame(0, 0);
                fade.InsertKeyFrame(1, 1);
                fade.Duration(std::chrono::milliseconds{fast});
                canvas.StartAnimation(L"Opacity", fade);
            }
        },
        .verticalPadding = 4
    });
}

void Theme::apply(controls::ContextMenu& menu) const {
    const auto palette = menu_tokens(*this);
    menu.set_tokens(palette);
    []([[maybe_unused]] auto& target, [[maybe_unused]] float fontSize) {
        if constexpr (requires { target.set_measure({}); }) {
            target.set_measure([fontSize](const controls::List& list) { return measure_menu(list, fontSize); });
        }
    }(menu, palette.fontSize);
    menu.set_vertical_padding(4);
    set_rows(menu, rows(menu.list(), *this));
}

void Theme::apply(controls::AutoSuggest& suggestions) const {
    suggestions.set_tokens(menu_tokens(*this));
    suggestions.set_vertical_padding(4);
    set_rows(suggestions, rows(suggestions.popup(), *this));
}
} // namespace composia::shadcn
