#include "Drawing.hpp"
#include "Motion.hpp"

#include <composia/Progress.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace composia::shadcn {
namespace {
detail::Brush track(const detail::Paint& p) {
    return p.brush(p.contrast ? p.colors.background : detail::mix(p.t.background, p.t.accent, .2f));
}

void bar_track(const detail::Paint& p, layout::Rect r) {
    p.fill(r, r.height / 2, track(p));
    if (p.contrast) { p.outline(r, r.height / 2, p.brush(p.colors.foreground)); }
}

void busy_bar(const detail::Paint& p, layout::Rect r, float elapsed) {
    const float height = std::min(r.height, 8.f);
    const float y = (r.height - height) / 2;
    bar_track(p, {0, y, r.width, height});
    const float time = std::fmod(elapsed + 450, 1800.f);
    const auto segment = [&](float delay, float duration) {
        const float phase = (time - delay) / duration;
        const float left = detail::ease((phase - .3f) / .7f, .4f, .6f);
        const float right = detail::ease(phase / .7f, .4f, .6f);
        p.fill({r.width * left, y, r.width * (right - left), height}, height / 2, p.accent());
    };
    segment(0, 1100);
    segment(850, 950);
}

void ring(const detail::Paint& p, layout::Rect r, float fraction, float turns = 0) {
    const float diameter = std::min(r.width, r.height);
    if (diameter <= 0) { return; }
    const float stroke = std::min(4.f, diameter / 8);
    const float radius = (diameter - stroke) / 2;
    const D2D1_POINT_2F center{r.width / 2, r.height / 2};
    const D2D1_ELLIPSE circle{center, radius, radius};
    auto* dc = p.draw.context().get();
    if (p.contrast) { dc->DrawEllipse(circle, p.brush(p.colors.foreground), stroke); }
    dc->DrawEllipse(circle, track(p), p.contrast ? std::max(stroke - 2, stroke / 2) : stroke);
    if (fraction <= 0) { return; }
    if (fraction >= 1) {
        dc->DrawEllipse(circle, p.accent(), stroke);
        return;
    }
    const auto point = [&](float offset) {
        const float angle = 2 * std::numbers::pi_v<float> * offset;
        return D2D1_POINT_2F{center.x + std::sin(angle) * radius, center.y - std::cos(angle) * radius};
    };
    const auto start = point(turns), end = point(turns + fraction);
    wil::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    wil::com_ptr<ID2D1PathGeometry> arc;
    THROW_IF_FAILED(factory->CreatePathGeometry(arc.put()));
    wil::com_ptr<ID2D1GeometrySink> sink;
    THROW_IF_FAILED(arc->Open(sink.put()));
    sink->BeginFigure(start, D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc({end, {radius, radius}, 0, D2D1_SWEEP_DIRECTION_CLOCKWISE,
                  fraction > .5f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL});
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    THROW_IF_FAILED(sink->Close());
    dc->DrawGeometry(arc.get(), p.accent(), stroke);
    dc->FillEllipse({start, stroke / 2, stroke / 2}, p.accent());
    dc->FillEllipse({end, stroke / 2, stroke / 2}, p.accent());
}
}

void Theme::apply(controls::Progress& progress, ProgressStyle style) const {
    progress.set_tokens(tokens_);
    progress.set_label_measure([style](std::wstring_view) {
        return style == ProgressStyle::ring ? layout::Size{24, 24} : layout::Size{0, 8};
    });
    progress.set_renderer([&progress, style, colors = colors_, contrast = contrast_,
                           motion = detail::Motion{animations_}, displayed = detail::Transition{},
                           busyStart = std::optional<detail::Time>{}]
        (ScopedSurfaceDraw& draw, const controls::Control& control, controls::State s, const controls::StyleTokens& t) mutable {
        // Progress is read-only, including under the pointer.
        s.hovered = false;
        const detail::Paint p{draw, t, s, colors, contrast};
        const auto& bar = static_cast<const controls::Progress&>(control);
        const auto r = detail::bounds(bar);
        const auto value = bar.value();
        auto frame = motion.frame();
        if (!value) {
            displayed = {};
            if (frame.enabled && !s.disabled) {
                if (!busyStart) { busyStart = frame.now; }
                const float elapsed = detail::milliseconds(frame.now, *busyStart);
                if (style == ProgressStyle::ring) {
                    // Both ends travel clockwise as the arc lengthens and shortens.
                    const float phase = std::fmod(elapsed, 2000.f) / 2000;
                    const float length = .4f - .28f * std::cos(2 * std::numbers::pi_v<float> * phase);
                    ring(p, r, length, 2 * phase);
                } else {
                    busy_bar(p, r, elapsed);
                }
                motion.request([&progress] { progress.invalidate(); });
                return;
            }
            busyStart.reset();
            // A stationary cue makes an unknown value distinct from zero.
            const float d = std::min({4.f, r.width / 5, r.height});
            for (int i = -1; i <= 1; ++i) {
                p.fill({(r.width - d) / 2 + i * d * 2, (r.height - d) / 2, d, d}, d / 2, p.accent());
            }
            return;
        }
        busyStart.reset();
        const float target = static_cast<float>((*value - bar.minimum()) / (bar.maximum() - bar.minimum()));
        // Fresh values can arrive every frame. Avoid restarting a slow lead-in on each update.
        const float fraction = displayed.to(frame, target, detail::normal, detail::Transition::Curve::decelerate);
        if (frame.moving) { motion.request([&progress] { progress.invalidate(); }); }
        if (style == ProgressStyle::ring) { ring(p, r, fraction); return; }
        const float height = std::min(r.height, 8.f);
        const float end = r.width * fraction;
        const float y = (r.height - height) / 2;
        bar_track(p, {0, y, r.width, height});
        if (end > 0) {
            auto* dc = draw.context().get();
            dc->PushAxisAlignedClip({0, y, end, y + height}, D2D1_ANTIALIAS_MODE_ALIASED);
            const auto pop = wil::scope_exit([&] { dc->PopAxisAlignedClip(); });
            p.fill({0, y, r.width, height}, height / 2, p.accent());
        }
    });
}

} // namespace composia::shadcn
