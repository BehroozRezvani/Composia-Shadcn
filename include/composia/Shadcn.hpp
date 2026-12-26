#pragma once

#include <composia/Control.hpp>
#include <optional>

namespace composia {
class Text;
}
namespace composia::controls {
class List;
class Picker;
class ContextMenu;
class AutoSuggest;
class Progress;
}

namespace composia::shadcn {

// Neutral color roles, 0xRRGGBB. Override a fill and its matching foreground together.
struct ColorScheme {
    std::uint32_t background{0xffffff}, foreground{0x0a0a0a};
    std::uint32_t card{0xffffff}, cardForeground{0x0a0a0a};
    std::uint32_t popover{0xffffff}, popoverForeground{0x0a0a0a};
    std::uint32_t primary{0x171717}, primaryForeground{0xfafafa};
    std::uint32_t secondary{0xf5f5f5}, secondaryForeground{0x171717};
    std::uint32_t muted{0xf5f5f5}, mutedForeground{0x737373};
    std::uint32_t accent{0xf5f5f5}, accentForeground{0x171717};
    std::uint32_t destructive{0xe7000b}, destructiveForeground{0xffffff};
    std::uint32_t border{0xe5e5e5}, input{0xe5e5e5}, ring{0xa1a1a1};

    [[nodiscard]] static ColorScheme light() noexcept { return {}; }
    [[nodiscard]] static ColorScheme dark() noexcept;
};

enum class ButtonStyle { primary, secondary, outline, ghost, destructive, link };
enum class ToggleStyle { checkBox, toggleSwitch };
enum class ProgressStyle { bar, ring };
enum class TextStyle { body, muted, label, title, headline };

// A snapshot of the UI thread's appearance. Renderers retain their own values.
// System contrast colors take precedence over a custom palette.
class Theme {
public:
    explicit Theme(const Appearance& = Appearance::current(), std::optional<ColorScheme> = {});
    [[nodiscard]] const ColorScheme& colors() const noexcept { return colors_; }
    [[nodiscard]] const controls::StyleTokens& tokens() const noexcept { return tokens_; }
    [[nodiscard]] bool dark() const noexcept { return dark_; }
    [[nodiscard]] bool high_contrast() const noexcept { return contrast_; }
    [[nodiscard]] bool animations() const noexcept { return animations_; }

    // Apply variants after styling the window. Style controls added later as you create them.
    void apply(ElementWindow&) const;
    void apply_tree(Element&) const;
    void apply(controls::Button&, ButtonStyle = ButtonStyle::primary) const;
    void apply(controls::Toggle&, ToggleStyle = ToggleStyle::checkBox) const;
    void apply(controls::RadioGroup&) const;
    void apply(controls::Slider&) const;
    void apply(controls::Splitter&) const;
    void apply(controls::Progress&, ProgressStyle = ProgressStyle::bar) const;
    void apply(TextBox&) const;
    void apply(controls::ScrollView&) const;
    void apply(controls::List&) const;
    void apply(controls::Picker&) const;
    void apply(controls::ContextMenu&) const;
    void apply(controls::AutoSuggest&) const;
    void apply(Text&, TextStyle = TextStyle::body) const;

private:
    ColorScheme colors_;
    controls::StyleTokens tokens_;
    bool dark_, contrast_, animations_;
};

} // namespace composia::shadcn
