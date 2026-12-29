#include "Drawing.hpp"
#include "Motion.hpp"
#include <algorithm>

namespace composia::shadcn {
namespace {
using namespace detail;
enum class Choice { box, radio, track };

void choice(controls::Control& control, const Theme& theme, Choice kind) {
    const float indicator = kind == Choice::track ? 32.f : 16.f;
    const float left = indicator + 12;
    auto label = Label::attach(control, theme.tokens().fontSize, left + 4, 28);
    control.set_renderer([&control, kind, left, colors = theme.colors(), contrast = theme.high_contrast(),
                          dark = theme.dark(), label, motion = Motion{theme.animations()}, check = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        const float y = r.height / 2;
        auto frame = motion.frame();
        const auto drag = kind == Choice::track ? static_cast<const controls::Toggle&>(c).drag_position()
                                                : std::nullopt;
        if (drag) { check = Transition{*drag}; }
        const float amount = drag ? *drag : check.to(frame, s.selected ? 1.f : 0.f);
        const auto ink = s.disabled ? t.disabled : t.accent;
        const auto edge = s.disabled && contrast ? t.disabled : t.border;
        const bool on = drag ? *drag > .5f : s.selected;
        const auto mark = contrast && !on ? t.foreground : t.accentForeground;
        if (kind == Choice::track) {
            const Rect track{4, y - 9, 32, 18};
            const auto base = contrast ? t.background : dark ? colors.muted : t.border;
            // Composite the thumb and track together so the track cannot show through the thumb.
            const bool fade = s.disabled && !contrast;
            auto* dc = draw.context().get();
            if (fade) {
                auto layer = D2D1::LayerParameters1({4, y - 9, 36, y + 9});
                layer.opacity = .5f;
                dc->PushLayer(layer, nullptr);
            }
            const auto pop = wil::scope_exit([&] { if (fade) { dc->PopLayer(); } });
            const auto trackColor = contrast ? (on ? ink : base) : mix(base, t.accent, amount);
            p.fill(track, 9, p.brush(trackColor));
            if (contrast) { p.outline(track, 9, p.text(on)); }
            const float x = 5 + 14 * amount;
            const auto dot = contrast ? mark : dark ? mix(t.foreground, t.accentForeground, amount) : t.background;
            p.fill({x, y - 8, 16, 16}, 8, p.brush(contrast && s.disabled && !s.selected ? t.disabled : dot));
            p.focus({1, y - 12, 38, 24}, 12);
        } else {
            const Rect box{4, y - 8, 16, 16};
            const bool radio = kind == Choice::radio;
            const float radius = radio ? 8.f : 4.f;
            p.fill(box, radius, dark && !contrast ? p.brush(colors.input, .3f) : p.brush(t.background));
            if (!radio && amount > 0) { p.fill(box, radius, p.brush(ink, amount)); }
            p.outline(box, radius, p.brush(s.selected ? ink : edge, !s.selected && s.disabled && !contrast ? .5f : 1.f));
            if (radio) {
                const float d = 8 * amount;
                p.fill({12 - d / 2, y - d / 2, d, d}, d / 2, p.brush(contrast && !s.disabled ? t.foreground : ink));
            } else if (amount > 0) {
                auto* dc = draw.context().get();
                const auto tick = p.brush(mark, amount);
                dc->DrawLine({7, y}, {10.5f, y + 3.5f}, tick, 1.8f);
                dc->DrawLine({9.8f, y + 3.5f}, {17, y - 4}, tick, 1.8f);
            }
            p.focus({1, y - 11, 22, 22}, radius + 3);
        }
        if (frame.moving) { motion.request([&control, left] { control.invalidate({0, 0, left, control.bounds().height}); }); }
        label->paint(draw, c.name(), t.fontSize, {left, 0, r.width - left - 4, r.height},
                     p.brush(s.disabled ? t.disabled : colors.foreground));
    });
}
}

void Theme::apply(controls::Toggle& toggle, ToggleStyle style) const {
    toggle.set_tokens(tokens_);
    const bool track = style == ToggleStyle::toggleSwitch;
    toggle.set_drag_travel(track ? 14.f : 0.f);
    choice(toggle, *this, track ? Choice::track : Choice::box);
}

void Theme::apply(controls::RadioGroup& group) const {
    group.set_tokens(tokens_);
    for (std::size_t i = 0; i < group.children().size(); ++i) {
        choice(group.option(i), *this, Choice::radio);
    }
}
} // namespace composia::shadcn
