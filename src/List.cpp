#include "Drawing.hpp"
#include "Motion.hpp"
#include "Rows.hpp"
#include <composia/Picker.hpp>
#include <winrt/Windows.UI.ViewManagement.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace composia::shadcn {
namespace detail {

bool auto_hide_scrollbars() noexcept {
    try { return winrt::Windows::UI::ViewManagement::UISettings{}.AutoHideScrollBars(); }
    catch (const winrt::hresult_error&) { return true; }
}

namespace {
constexpr float rowMargin = 12, checkWidth = 24, treeWidth = 20;
constexpr float shortcutShare = .45f, shortcutGap = 8;

float level_indent(const controls::Items& items, std::size_t index) {
    return items.level ? 16 * static_cast<float>(items.level(index)) : 0;
}

struct Row {
    Label label, shortcut;
    controls::List::Index index;
    Transition selection;
};

std::pair<Rect, float> row_shape(layout::Size size, bool list) {
    return {{4, 0, size.width - 8, size.height}, list ? 6.f : 4.f};
}

void chevron(Paint p, float x, float y, bool expanded, Brush ink) {
    auto* dc = p.draw.context().get();
    if (expanded) {
        dc->DrawLine({x - 4, y - 2}, {x, y + 2}, ink, 1.3f);
        dc->DrawLine({x, y + 2}, {x + 4, y - 2}, ink, 1.3f);
    } else {
        dc->DrawLine({x - 2, y - 4}, {x + 2, y}, ink, 1.3f);
        dc->DrawLine({x + 2, y}, {x - 2, y + 4}, ink, 1.3f);
    }
}
}

layout::Size measure_menu(const controls::List& list, float fontSize) {
    // The menu can be repopulated between openings. Only measure text the theme draws.
    const auto& items = list.items();
    Label label;
    layout::Size result{0, std::ceil(32 * fontSize / 14)};
    for (std::size_t i = 0; i < items.count; ++i) {
        if (items.separator && items.separator(i)) { continue; }
        const auto text = label.measure(items.label(i), fontSize);
        float width = text.width;
        float height = text.height;
        if (items.accelerator) {
            if (const auto key = items.accelerator(i); !key.empty()) {
                const auto shortcut = label.measure(key, fontSize);
                // The shortcut gets at most this fraction of the text area.
                width = std::max(width + shortcutGap + shortcut.width, std::ceil(shortcut.width / shortcutShare));
                height = std::max(height, shortcut.height);
            }
        }
        if (items.level || items.expanded) { width += treeWidth + level_indent(items, i); }
        result.width = std::max(result.width, width);
        result.height = std::max(result.height, height + 8);
    }
    result.width += 2 * rowMargin + (items.checked ? checkWidth : 0);
    return result;
}

// Each controller owns its list. Keep at most 32 shaped labels, independent
// of model size. A popup starts with its current selection on every open.
RowPainters rows(const controls::List& list, const Theme& theme, controls::List* view,
                 controls::Picker* picker) {
    // The list can outlive its trigger. Keep the committed value separate from the keyboard preview.
    struct Selection {
        controls::List::Index value;
        Connection changed;
    };
    std::shared_ptr<Selection> committed;
    if (picker) {
        committed = std::make_shared<Selection>();
        committed->value = picker->selected();
        committed->changed = picker->on_selection([&list, weak = std::weak_ptr{committed}](auto) {
            if (auto current = weak.lock()) {
                // An earlier handler may have redirected this selection.
                current->value = list.selected();
                // Preview damage may exclude the previously committed row.
                for (const auto& row : list.children()) { row->invalidate(); }
            }
        });
    }
    auto focus = [isList = view != nullptr, colors = theme.colors(), contrast = theme.high_contrast()]
        (ScopedSurfaceDraw& draw, std::size_t, std::wstring_view, layout::Size size, State s, const StyleTokens& t) {
        if (!s.focusVisible) { return; }
        const auto [r, radius] = row_shape(size, isList);
        Paint{draw, t, s, colors, contrast}.focus(r, radius);
    };
    auto row = [&list, view, committed, colors = theme.colors(), contrast = theme.high_contrast(),
                motion = Motion{view && theme.animations()}, cache = std::array<Row, 32>{}]
        (ScopedSurfaceDraw& draw, std::size_t i, std::wstring_view text, layout::Size size, State s, const StyleTokens& t) mutable {
        const Paint p{draw, t, s, colors, contrast};
        auto& row = cache[i % cache.size()];
        if (row.index != i || !row.label.matches(text)) {
            row.index = i;
            row.selection = {};
        }
        const bool menu = list.role() == controls::ListRole::menu;
        const bool selected = s.selected && !menu;
        const bool hot = !s.disabled && (s.hovered || s.pressed || s.selected);
        auto frame = motion.frame();
        const float amount = row.selection.to(frame, selected && !s.disabled ? 1.f : 0.f);
        const float y = size.height / 2;
        const auto [r, radius] = row_shape(size, view != nullptr);
        if (contrast && hot) { p.fill(r, radius, p.brush(t.accent)); }
        if (!contrast) {
            const float hover = view && !s.pressed ? .5f : 1.f;
            const float alpha = hot && (s.hovered || s.pressed || menu) ? std::max(hover, amount) : amount;
            if (alpha > 0) { p.fill(r, radius, p.brush(colors.accent, alpha)); }
        }
        if (frame.moving && view) { motion.request([view] { view->invalidate(); }); }
        const auto ink = contrast ? p.text(hot) : hot ? p.brush(colors.accentForeground) : p.text();
        const auto& items = list.items();
        float left = rowMargin;
        if (items.level || items.expanded) {
            left += level_indent(items, i);
            if (items.expanded) {
                if (auto open = items.expanded(i)) { chevron(p, left + 4, y, *open, ink); }
            }
            left += treeWidth;
        }
        if (items.checked) {
            if (s.checked) {
                draw.context()->DrawLine({left, y}, {left + 4, y + 4}, ink, 1.5f);
                draw.context()->DrawLine({left + 3, y + 4}, {left + 11, y - 4}, ink, 1.5f);
            }
            left += checkWidth;
        }
        float right = size.width - rowMargin;
        if (committed && !menu && !items.checked) {
            if (committed->value == i) {
                draw.context()->DrawLine({right - 12, y}, {right - 8, y + 4}, ink, 1.5f);
                draw.context()->DrawLine({right - 9, y + 4}, {right - 1, y - 4}, ink, 1.5f);
            }
            right -= 20;
        }
        const float textHeight = size.height;
        if (items.accelerator) {
            const auto key = items.accelerator(i);
            if (!key.empty()) {
                const float width = std::max(0.f, (right - left) * shortcutShare);
                row.shortcut.paint(draw, key, t.fontSize, {right - width, 0, width, textHeight},
                                   contrast || s.disabled ? ink : p.brush(colors.mutedForeground), DWRITE_TEXT_ALIGNMENT_TRAILING);
                right -= std::min(width, std::ceil(row.shortcut.width())) + shortcutGap;
            }
        }
        row.label.paint(draw, text, t.fontSize, {left, 0, right - left, textHeight}, ink);
    };
    return {std::move(row), std::move(focus)};
}
}

namespace {
// Older 0.4 SDKs can only paint above children through the scrollbar.
void set_focus_renderer(auto& view, controls::Control::Renderer paint) {
    if constexpr (requires { view.set_overlay_renderer({}); }) {
        view.set_renderer({});
        view.set_overlay_renderer(std::move(paint));
    } else {
        view.set_renderer(std::move(paint));
    }
}
}

void Theme::apply(controls::ScrollView& view) const {
    auto tokens = tokens_;
    if (contrast_) {
        tokens.background = colors_.background;
        tokens.foreground = colors_.foreground;
    }
    view.set_tokens(tokens);
    const auto* list = dynamic_cast<const controls::List*>(&view);
    const float radius = list ? 6.f : 4.f;
    const auto outline = [list](controls::State s) { return s.focusVisible && (!list || !list->current()); };
    set_focus_renderer(view, [&view, outline, radius, colors = colors_, contrast = contrast_, outlined = false]
        (ScopedSurfaceDraw& draw, const controls::Control& c, controls::State s, const controls::StyleTokens& t) mutable {
        const bool show = outline(s);
        // A heading can become current with only that row invalidated.
        if (outlined && !show && s.focusVisible) { view.invalidate(); }
        outlined = show;
        if (show && (!view.scrollbar() || view.scroll_limit() == 0)) {
            detail::Paint{draw, t, s, colors, contrast}.focus(detail::bounds(c), radius);
        }
    });
    view.set_scrollbar_renderer([&owner = view, outline, radius, colors = colors_, contrast = contrast_,
                                 autoHide = detail::auto_hide_scrollbars(),
                                 motion = detail::Motion{animations_ && !contrast_},
                                 width = detail::Transition{}, opacity = detail::Transition{},
                                 offset = std::optional<double>{}, wasActive = false, lastActive = detail::Time{}]
        (ScopedSurfaceDraw& draw, const controls::ScrollView& view, const controls::ScrollView::Scrollbar& bar,
         const controls::StyleTokens& t) mutable {
        const detail::Paint p{draw, t, view.state(), colors, contrast};
        auto frame = motion.frame();
        const bool wide = bar.hovered || bar.dragging;
        const bool vertical = bar.track.height > bar.track.width;
        const bool active = wide || view.hovered();
        // Start the hold when the pointer leaves, even after a long idle hover.
        if (wasActive || (offset && *offset != view.scroll_offset())) { lastActive = frame.now; }
        wasActive = active;
        offset = view.scroll_offset();
        const float hold = 900 - detail::milliseconds(frame.now, lastActive);
        const float alpha = opacity.to(frame, !autoHide || active || hold > 0 || !frame.enabled ? 1.f : 0.f);
        const float expand = width.to(frame, wide ? 1.f : 0.f);
        const float thickness = 2 + 4 * expand;
        const auto resize = [&](layout::Rect r) {
            // Grow toward the content and leave the pointer target to ScrollView.
            if (vertical) { r.x += r.width - thickness; r.width = thickness; }
            else { r.y += r.height - thickness; r.height = thickness; }
            return r;
        };
        if (frame.moving || (autoHide && frame.enabled && !active && hold > 0)) {
            motion.request([&owner, vertical] {
                const auto b = owner.bounds();
                owner.invalidate(vertical ? layout::Rect{b.width - 9, 0, 9, b.height}
                                          : layout::Rect{0, b.height - 9, b.width, 9});
            }, frame.moving ? 16 : static_cast<int>(std::ceil(hold)));
        }
        // Paint the cue under the thumb so it still shows the scroll position.
        if (outline(p.state)) { p.focus(detail::bounds(view), radius); }
        if (alpha <= 0) { return; }
        if (expand > 0) {
            p.fill(resize(bar.track), thickness / 2, contrast ? p.brush(t.background) : p.brush(colors.foreground, .04f * alpha * expand));
        }
        const auto ink = contrast ? p.text() : p.state.disabled ? p.brush(t.disabled, alpha)
                                                              : p.brush(colors.foreground, (bar.dragging ? .8f : .48f) * alpha);
        p.fill(resize(bar.thumb), thickness / 2, ink);
    });
}

void Theme::apply(controls::List& list) const {
    apply(static_cast<controls::ScrollView&>(list));
    detail::set_rows(list, detail::rows(list, *this, &list));
    list.set_separator_renderer([colors = colors_, contrast = contrast_]
        (ScopedSurfaceDraw& draw, std::size_t, layout::Size size, const controls::StyleTokens& t) {
        const detail::Paint p{draw, t, {}, colors, contrast};
        p.fill({8, std::floor(size.height / 2), size.width - 16, 1}, 0, p.brush(colors.border));
    });
}

} // namespace composia::shadcn
