#include "Drawing.hpp"
#include "Motion.hpp"
#include <algorithm>

namespace composia::shadcn {
void Theme::apply(controls::Button& button, ButtonStyle style) const {
    using namespace detail;
    button.set_tokens(tokens_);
    const float inset = style == ButtonStyle::link ? 4.f : 16.f;
    auto label = Label::attach(button, tokens_.fontSize, inset * 2, 36, DWRITE_TEXT_ALIGNMENT_CENTER);
    button.set_renderer([&button, label, style, inset, colors = colors_, contrast = contrast_, dark = dark_,
                         motion = Motion{animations_}, hover = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        auto f = motion.frame();
        const float hot = hover.to(f, s.disabled ? 0.f : s.pressed ? 1.5f : s.hovered ? 1.f : 0.f);
        if (f.moving) { motion.request([&button] { button.invalidate(); }); }
        auto ink = t.foreground;
        const float alpha = s.disabled && !contrast ? .5f : 1.f;
        if (contrast) {
            const bool active = !s.disabled && (s.hovered || s.pressed);
            ink = active ? t.accentForeground : t.foreground;
            p.fill(r, t.radius, p.brush(active ? t.accent : t.background));
            p.outline(r, t.radius, p.text(active));
        } else {
            switch (style) {
            case ButtonStyle::primary:
                p.fill(r, t.radius, p.brush(t.accent, alpha * (1 - .1f * hot)));
                ink = t.accentForeground;
                break;
            case ButtonStyle::destructive:
                p.fill(r, t.radius, p.brush(colors.destructive, alpha * (1 - .1f * hot)));
                ink = colors.destructiveForeground;
                break;
            case ButtonStyle::secondary:
                p.fill(r, t.radius, p.brush(colors.secondary, alpha * (1 - .2f * hot)));
                ink = colors.secondaryForeground;
                break;
            case ButtonStyle::outline:
                if (dark) { p.fill(r, t.radius, p.brush(colors.input, (.3f + .2f * hot) * alpha)); }
                else { p.fill(r, t.radius, p.brush(mix(t.background, t.hover, std::min(1.f, hot)), alpha)); }
                p.outline(r, t.radius, p.brush(t.border, alpha));
                break;
            case ButtonStyle::ghost:
                if (hot > 0) {
                    p.fill(r, t.radius, p.brush(t.hover, std::min(1.f, hot) * (dark ? .5f : 1.f)));
                    ink = colors.accentForeground;
                }
                break;
            case ButtonStyle::link:
                ink = t.accent;
                break;
            }
        }
        const auto text = p.brush(!s.disabled ? ink : contrast ? t.disabled : mix(ink, t.background, .5f));
        label->paint(draw, c.name(), t.fontSize, {inset, 0, r.width - 2 * inset, r.height},
                     text, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (style == ButtonStyle::link && (s.hovered || s.focusVisible) && !s.disabled && !c.name().empty()) {
            const float w = std::min(r.width, label->width());
            p.fill({(r.width - w) / 2, (r.height + t.fontSize) / 2 + 2, w, 1}, 0, text);
        }
        p.focus(r, t.radius);
    });
}
} // namespace composia::shadcn
