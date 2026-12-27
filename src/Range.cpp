#include "Drawing.hpp"
#include "Motion.hpp"
#include <composia/ElementAccessibility.hpp>
#include <algorithm>

namespace composia::shadcn {
namespace {
using namespace detail;

Rect along(bool vertical, float start, float center, float length, float thickness) {
    return vertical ? Rect{center - thickness / 2, start, thickness, length}
                    : Rect{start, center - thickness / 2, length, thickness};
}
}

void Theme::apply(controls::Slider& slider) const {
    slider.set_tokens(tokens_);
    slider.set_label_measure([](std::wstring_view) { return layout::Size{24, 24}; });
    slider.set_renderer([&slider, vertical = slider.axis() == layout::Axis::vertical,
                         colors = colors_, contrast = contrast_, motion = Motion{animations_}, halo = Transition{}]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        const auto& range = std::get<ElementAccessibility::RangeValue>(c.accessibility()->value);
        const double span = range.maximum - range.minimum;
        const float value = span > 0 ? float((range.value - range.minimum) / span) : 0;
        const float length = vertical ? r.height : r.width;
        const float center = (vertical ? r.width : r.height) / 2;
        const float radius = std::min({8.f, length / 2, center});
        const float inset = std::min(length / 2, radius + 4);
        const float at = std::clamp((vertical ? 1 - value : value) * length, inset, length - inset);
        const float start = std::min(4.f, inset);
        p.fill(along(vertical, start, center, length - start * 2, 6), 3, p.brush(contrast ? colors.border : colors.muted));
        p.fill(along(vertical, vertical ? at : start, center, (vertical ? length - at : at) - start, 6), 3, p.accent());
        auto frame = motion.frame();
        const float alpha = halo.to(frame, !s.disabled && (s.pressed || s.focusVisible || s.hovered) ? 1.f : 0.f);
        if (alpha > 0) {
            const float outer = std::min({radius + 4, length / 2, center});
            p.fill(along(vertical, at - outer, center, outer * 2, outer * 2), outer,
                   p.brush(contrast ? colors.foreground : t.focus, contrast ? 1.f : alpha * .5f));
        }
        const auto thumb = along(vertical, at - radius, center, radius * 2, radius * 2);
        const auto fill = s.disabled ? mix(t.background, 0xffffff, .5f) : 0xffffff;
        p.fill(thumb, radius, p.brush(contrast ? t.background : fill));
        p.outline(thumb, radius, p.accent(), s.pressed ? 2 : 1);
        if (frame.moving) {
            motion.request([&slider, vertical, at, center] {
                slider.invalidate(along(vertical, at - 12, center, 24, 24));
            });
        }
    });
}

void Theme::apply(controls::Splitter& splitter) const {
    splitter.set_tokens(tokens_);
    splitter.set_renderer([vertical = splitter.axis() == layout::Axis::horizontal, colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, const controls::Control& c, State s, const StyleTokens& t) {
        const Paint p{draw, t, s, colors, contrast};
        const auto r = bounds(c);
        const bool active = !s.disabled && (s.hovered || s.pressed);
        const float center = (vertical ? r.width : r.height) / 2;
        const auto color = active ? p.accent() : s.disabled && contrast ? p.text() : p.brush(colors.border);
        p.fill(along(vertical, 0, center, vertical ? r.height : r.width, active ? 3 : 1), 1, color);
        p.focus(r);
    });
}

} // namespace composia::shadcn
