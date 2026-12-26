#include "Drawing.hpp"
#include <cmath>

namespace composia::shadcn {

ColorScheme ColorScheme::dark() noexcept {
    return {
        0x0a0a0a, 0xfafafa, 0x171717, 0xfafafa, 0x171717, 0xfafafa,
        0xe5e5e5, 0x171717, 0x262626, 0xfafafa,
        0x262626, 0xa1a1a1, 0x262626, 0xfafafa,
        0xb52a31, 0xffffff, 0x262626, 0x333333, 0x737373
    };
}

std::uint32_t detail::mix(std::uint32_t a, std::uint32_t b, float amount) {
    const auto channel = [&](int shift) {
        return static_cast<unsigned>(std::lround(std::lerp(float((a >> shift) & 255), float((b >> shift) & 255), amount)));
    };
    return (channel(16) << 16) | (channel(8) << 8) | channel(0);
}

Theme::Theme(const Appearance& a, std::optional<ColorScheme> scheme)
    : colors_(scheme.value_or(a.dark ? ColorScheme::dark() : ColorScheme::light())),
      tokens_(controls::StyleTokens::from(a)), dark_(a.dark), contrast_(a.highContrast),
      animations_(a.animations && !a.highContrast) {
    tokens_.radius = 8;
    tokens_.padding = 12;
    if (contrast_) {
        const auto& c = a.colors;
        colors_ = {c.window, c.windowText, c.window, c.windowText, c.window, c.windowText,
                   c.highlight, c.highlightText, c.buttonFace, c.buttonText,
                   c.window, c.windowText, c.highlight, c.highlightText,
                   c.highlight, c.highlightText, c.windowText, c.buttonText, c.windowText};
        return;
    }
    tokens_.background = colors_.background;
    tokens_.foreground = colors_.foreground;
    tokens_.accent = colors_.primary;
    tokens_.accentForeground = colors_.primaryForeground;
    tokens_.border = colors_.input;
    tokens_.disabled = detail::mix(colors_.foreground, colors_.background, .5f);
    tokens_.focus = colors_.ring;
    tokens_.hover = colors_.accent;
    tokens_.pressed = detail::mix(colors_.accent, colors_.foreground, .06f);
}

} // namespace composia::shadcn
