#include <composia/Shadcn.hpp>
#include "../src/Motion.hpp"
#include "../src/Rows.hpp"
#include <composia/Application.hpp>
#include <composia/TextLayout.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/TextBox.hpp>
#include <composia/Picker.hpp>
#include <composia/Progress.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/Panel.hpp>
#include <composia/Text.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string_view>

using namespace composia;
namespace ui = composia::controls;
using shadcn::Theme;

namespace {
void require(bool condition, const char* message) {
    if (!condition) { throw std::runtime_error(message); }
}

// Read a DIP position from the actual Composition atlas, including its BeginDraw offset.
std::uint32_t pixel(Application& app, ElementTree& tree, float x, float y, UINT dpi = 96, UINT width = 1, UINT height = 1) {
    using namespace winrt::Windows::Graphics::DirectX;
    const auto& graphics = app.graphics();
    auto surface = graphics.composition_device().CreateDrawingSurface({512, 512},
        DirectXPixelFormat::B8G8R8A8UIntNormalized, DirectXAlphaMode::Premultiplied);
    tree.update_layout();
    ScopedSurfaceDraw draw{surface, graphics, dpi};
    tree.paint(draw);
    auto* dc = draw.context().get();
    wil::com_ptr<ID2D1Bitmap1> copy;
    const auto properties = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        dc->GetPixelFormat());
    THROW_IF_FAILED(dc->CreateBitmap({width, height}, nullptr, 0, properties, copy.put()));
    const auto offset = draw.update_offset();
    const UINT32 left = offset.x + static_cast<UINT32>(x * dpi / 96);
    const UINT32 top = offset.y + static_cast<UINT32>(y * dpi / 96);
    const D2D1_RECT_U source{left, top, left + width, top + height};
    // CopyFromRenderTarget requires an empty clip stack. Restore the surface clip before finish.
    dc->PopAxisAlignedClip();
    const HRESULT copied = copy->CopyFromRenderTarget(nullptr, dc, &source);
    dc->PushAxisAlignedClip(draw.update_bounds(), D2D1_ANTIALIAS_MODE_ALIASED);
    THROW_IF_FAILED(copied);
    draw.finish();
    D2D1_MAPPED_RECT data;
    THROW_IF_FAILED(copy->Map(D2D1_MAP_OPTIONS_READ, &data));
    // Larger patches let tests find ink without depending on a particular glyph rasterizer.
    std::uint32_t color{};
    for (UINT row = 0; row < height; ++row) {
        for (UINT col = 0; col < width; ++col) {
            auto* b = data.bits + row * data.pitch + 4 * col;
            color = std::max(color, std::uint32_t((b[2] << 16) | (b[1] << 8) | b[0]));
        }
    }
    THROW_IF_FAILED(copy->Unmap());
    return color;
}

void motion() {
    using namespace shadcn::detail;
    using namespace std::chrono_literals;
    require(!Theme{Appearance{.animations = false}}.animations(), "Ignored the system motion preference");
    Transition t;
    Frame first{Time{}, true};
    require(t.to(first, 0) == 0 && !first.moving, "An initial state started an animation");
    require(t.to(first, 1) == 0 && first.moving, "The first frame skipped the starting state");
    Frame mid{first.now + 40ms, true};
    const auto value = t.to(mid, 1);
    require(value > 0 && value < 1 && t.to(mid, 0) == value, "Reversing changed the displayed value");
    Frame end{mid.now + 150ms, true};
    require(t.to(end, 0) == 0 && !end.moving, "The transition did not finish");
    t.to(end, 1);
    Frame reduced{end.now + 5ms, false};
    require(t.to(reduced, 1) == 1 && !reduced.moving, "Disabling animations left a transition running");
}

// Pump the desktop dispatcher until a renderer damages the tree. A missing tick
// fails on the deadline, independent of the machine's frame rate.
void next_frame(ElementTree& tree) {
    const auto deadline = GetTickCount64() + 3000;
    while (!tree.take_dirty_bounds()) {
        require(GetTickCount64() < deadline, "An animation did not request another frame");
        MsgWaitForMultipleObjectsEx(0, nullptr, 30, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
}

void motion_lifetime() {
    using shadcn::detail::Motion;
    auto target = std::make_shared<Element>();
    ElementTree tree(target);
    tree.set_viewport({50, 50});
    (void)tree.take_dirty_bounds();
    bool stale{};
    for (int i = 0; i < 100; ++i) {
        Motion abandoned{true};
        abandoned.request([&] { stale = true; }, 1);
    }
    Motion reduced{false};
    reduced.request([&] { stale = true; }, 1);
    Motion live{true};
    int paints{};
    live.request([&] { stale = true; }, 500);
    live.request([&] { ++paints; target->invalidate(); });
    next_frame(tree);
    require(!stale && paints == 1, "A cancelled or superseded repaint ran");
}

void buttons(Application& app) {
    using namespace shadcn;
    for (bool dark : {false, true}) {
        const Theme theme{Appearance{.dark = dark, .animations = false}};
        const auto colors = theme.colors();
        auto button = std::make_shared<ui::Button>(L"Accept", [] {});
        ElementTree tree(button);
        tree.set_viewport({160, 36});
        tree.set_background(colors.background);
        theme.apply(*button);
        require(pixel(app, tree, 14, 18, 144) == colors.primary && button->desired_size().height >= 36,
                "Primary button at 150% DPI");
        require(pixel(app, tree, 0, 0) == colors.background, "Button lost its rounded corners");
        tree.pointer({PointerEvent::Kind::move, {50, 18}});
        require(pixel(app, tree, 14, 18) != colors.primary, "No hover feedback");
        tree.pointer_leave();
        theme.apply(*button, ButtonStyle::secondary);
        require(pixel(app, tree, 14, 18) == colors.secondary, "Secondary fill");
        theme.apply(*button, ButtonStyle::outline);
        require(pixel(app, tree, 0, 18) == colors.input, "Outline border");
        theme.apply(*button, ButtonStyle::ghost);
        require(pixel(app, tree, 14, 18) == colors.background, "Ghost filled while at rest");
        tree.pointer({PointerEvent::Kind::move, {50, 18}});
        require(pixel(app, tree, 14, 18) != colors.background, "Missing ghost hover");
        theme.apply(*button, ButtonStyle::link);
        require(pixel(app, tree, 80, 27) == colors.primary, "Missing link underline");
        tree.pointer_leave();
        theme.apply(*button, ButtonStyle::destructive);
        require(pixel(app, tree, 14, 18) == colors.destructive, "Destructive fill");
        button->set_enabled(false);
        require(pixel(app, tree, 14, 18) != colors.destructive, "Disabled button still appears active");
    }
    auto palette = ColorScheme::light();
    palette.primary = 0x175be0;
    auto button = std::make_shared<ui::Button>(L"Save", [] {});
    ElementTree tree(button);
    tree.set_viewport({150, 36});
    Theme{Appearance{}, palette}.apply(*button);
    require(pixel(app, tree, 9, 18) == palette.primary, "Custom palette did not outlive Theme");
    const Appearance contrast{.highContrast = true, .colors = {.window = 0x010203, .windowText = 0xffffff,
        .buttonFace = 0x152030, .buttonText = 0xffffff, .highlight = 0x008080, .highlightText = 0xffffff}};
    Theme{contrast, palette}.apply(*button, ButtonStyle::destructive);
    require(pixel(app, tree, 12, 18) == contrast.colors.buttonFace, "Contrast colors lost to custom colors");
}

void keyboard_focus(Application& app) {
    const Theme theme{Appearance{.highContrast = true, .colors = {.window = 0, .windowText = 0xffffff,
        .buttonFace = 0xffffff, .buttonText = 0, .highlight = 0x003399, .highlightText = 0xffffff}}};
    const auto check = [&](std::shared_ptr<ui::Control> control) {
        ElementWindow window(app, L"Focus", 200, 90, control);
        theme.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 36});
        require(pixel(app, tree, 1, 18) == 0xffffff, "Unfocused control has a thick border");
        tree.focus(control.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
        require(control->focus_visible() && pixel(app, tree, 1, 18) == 0, "High contrast focus is invisible");
    };
    check(std::make_shared<ui::Button>(L"Save", [] {}));
    check(std::make_shared<ui::Dropdown>(L"Choose", ui::Items::strings({L"Blue"})));
    check(std::make_shared<ui::Menu>(L"Edit", ui::Items::strings({L"Copy"})));

    for (bool empty : {false, true}) {
        auto items = empty ? ui::Items{} : ui::Items::strings({L"Heading", L"Prague"});
        items.selectable = [](std::size_t i) { return i != 0; };
        auto list = std::make_shared<ui::List>(L"Cities", items);
        ElementWindow window(app, L"List focus", 200, 90, list);
        theme.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 80});
        tree.focus(list.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
        require(!list->current() && !list->selected() && pixel(app, tree, 1, 48) == 0xffffff,
                "A list with no current row lost keyboard focus");
        if (!empty) {
            (void)tree.take_dirty_bounds();
            tree.key({VK_DOWN, true});
            (void)tree.take_dirty_bounds(); // The heading alone was invalidated.
            require(list->current() == 0 && !list->selected() && pixel(app, tree, 1, 48) == 0,
                    "The list outline remained after moving to a heading");
            const auto damage = tree.take_dirty_bounds();
            require(damage && damage->height == 80, "Moving to a heading left part of the old outline");
        }
    }
}

void scrolling_focus(Application& app) {
    const auto content = [](std::size_t) {
        return std::make_shared<Panel>([](ScopedSurfaceDraw& draw, layout::Size size) {
            draw.context()->FillRectangle({0, 0, size.width, size.height}, draw.solid_brush(0x404040));
        });
    };
    const auto check = [&](const auto& view) {
        ElementWindow window(app, L"Scrolling focus", 200, 90, view);
        Theme{Appearance{}}.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 80});
        const auto idle = pixel(app, tree, 0, 40);
        require(idle == 0x404040 && view->scroll_limit() > 0, "Expected opaque scrolling content");
        tree.focus(view.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
        require(view->focus_visible() && pixel(app, tree, 0, 40) != idle,
                "Opaque scrolling content covered the keyboard focus ring");
        if constexpr (requires { view->set_overlay_renderer({}); }) {
            if (view->scroll_limit() == 0) { return; }
            view->set_scrollbar(false);
            require(pixel(app, tree, 0, 40) != idle, "Hiding the scrollbar hid the focus ring");
            view->set_scrollbar(true);
            tree.set_viewport({180, 400});
            require(pixel(app, tree, 0, 40) != idle && view->scroll_limit() == 0,
                    "The focus ring disappeared when the content fit");
            tree.focus(nullptr);
            require(pixel(app, tree, 0, 40) == idle, "The scroll view kept its focus ring after losing focus");
        }
    };
    auto view = std::make_shared<ui::ScrollView>(L"Page");
    auto page = content(0);
    page->set_preferred_size({180, 400});
    view->set_content(page);
    check(view);

    auto items = ui::Items::strings({L"One", L"Two", L"Three"});
    items.content = content;
    check(std::make_shared<ui::List>(L"Cards", items));
}

void choices(Application& app) {
    using Kind = PointerEvent::Kind;
    const Theme theme{Appearance{.animations = false}};
    auto box = std::make_shared<ui::Toggle>(L"Notifications");
    ElementTree tree(box);
    tree.set_viewport({200, 32});
    tree.set_background(theme.colors().background);
    theme.apply(*box);
    require(pixel(app, tree, 12, 16) == theme.colors().background, "Empty checkbox");
    tree.focus(box.get());
    tree.key({VK_SPACE, true});
    tree.key({VK_SPACE, false});
    require(box->checked() && pixel(app, tree, 8, 11) == theme.colors().primary, "Checked fill");
    theme.apply(*box, shadcn::ToggleStyle::toggleSwitch);
    require(pixel(app, tree, 27, 16) == theme.colors().background, "Switch thumb");
    const auto send = [&](Kind kind, float x) {
        tree.pointer({kind, {x, 16}, PointerEvent::Button::left});
    };
    send(Kind::down, 27);
    send(Kind::move, 13);
    require(box->drag_position() == 0 && box->checked() &&
            pixel(app, tree, 13, 16) == theme.colors().background, "Switch drag did not preview");
    tree.key({VK_ESCAPE, true});
    send(Kind::up, 13);
    require(box->checked() && !box->drag_position(), "Escape did not cancel");
    send(Kind::down, 27);
    send(Kind::move, 13);
    send(Kind::up, 13);
    require(!box->checked(), "Switch release");
    const auto off = pixel(app, tree, 28, 16);
    box->set_enabled(false);
    const auto disabled = pixel(app, tree, 28, 16);
    require(disabled > off && disabled < theme.colors().background, "Disabled off switch");
    box->set_checked(true);
    require(pixel(app, tree, 27, 16) == theme.colors().background, "Disabled thumb picked up track color");
    const Theme dark{Appearance{.dark = true, .animations = false}};
    dark.apply(*box, shadcn::ToggleStyle::toggleSwitch);
    tree.set_background(dark.colors().card);
    // An eight-bit layer can round either half of the composite by one level.
    const auto thumb = pixel(app, tree, 27, 16);
    require(thumb >= 0x161616 && thumb <= 0x181818, "Disabled dark thumb picked up track color");
    box->set_enabled(true);
    theme.apply(*box);
    send(Kind::down, 13);
    send(Kind::move, 29);
    require(!box->drag_position(), "Checkbox kept the switch gesture");
    send(Kind::up, 29);
    auto group = std::make_shared<ui::RadioGroup>(L"Sort", std::vector<std::wstring>{L"Date", L"Size"});
    theme.apply(*group);
    ElementTree radios(group);
    radios.set_viewport({180, 80});
    radios.update_layout();
    radios.focus(group.get());
    radios.key({VK_DOWN, true});
    const auto r = group->option(1).viewport_bounds();
    require(group->selected() == 1 && pixel(app, radios, 12, r.y + r.height / 2) == theme.colors().primary,
            "Keyboard radio selection");

    dark.apply(*box);
    box->set_checked(false);
    dark.apply(*group);
    radios.set_background(dark.colors().card);
    const auto empty = group->option(0).viewport_bounds();
    const auto tint = pixel(app, tree, 12, 16);
    require(tint > dark.colors().card && tint < dark.colors().input &&
            pixel(app, radios, 12, empty.y + empty.height / 2) == tint,
            "Unchecked dark choices did not tint their card");
}

void ranges(Application& app) {
    const Theme theme{Appearance{.dark = true, .animations = false}};
    for (auto axis : {layout::Axis::horizontal, layout::Axis::vertical}) {
        const bool vertical = axis == layout::Axis::vertical;
        auto slider = std::make_shared<ui::Slider>(L"Gain", -50, 50, 25, 1, 10, axis);
        theme.apply(*slider);
        ElementTree tree(slider);
        tree.set_background(theme.colors().background);
        tree.set_viewport(vertical ? layout::Size{40, 200} : layout::Size{200, 40});
        require(pixel(app, tree, vertical ? 20 : 150, vertical ? 50 : 20) == 0xffffff, "Slider thumb");
        require(pixel(app, tree, vertical ? 20 : 60, vertical ? 140 : 20) == theme.colors().primary,
                "Slider filled the wrong end");
        const auto x = vertical ? 10.f : 150.f, y = vertical ? 50.f : 10.f;
        require(pixel(app, tree, x, y) == theme.colors().background, "Idle halo");
        tree.pointer({PointerEvent::Kind::move, {10, 10}});
        require(pixel(app, tree, x, y) != theme.colors().background, "Missing slider halo");
        tree.pointer_leave();
        slider->set_value(vertical ? 50 : -50);
        require(pixel(app, tree, vertical ? 20 : 12, vertical ? 12 : 20) == 0xffffff, "Endpoint clipped thumb");
        slider->set_enabled(false);
        const auto dim = pixel(app, tree, vertical ? 20 : 12, vertical ? 12 : 20);
        require(dim < 0xffffff && dim > theme.colors().muted, "Disabled slider did not dim the thumb");

        auto splitter = std::make_shared<ui::Splitter>(L"Divider", 0, 200, 100, axis);
        theme.apply(*splitter);
        ElementTree panes(splitter);
        panes.set_viewport(vertical ? layout::Size{200, 9} : layout::Size{9, 200});
        const auto idle = pixel(app, panes, 4, 4);
        panes.pointer({PointerEvent::Kind::move, {4, 4}});
        require(pixel(app, panes, 4, 4) != idle, "No divider feedback");
        splitter->set_enabled(false);
        require(pixel(app, panes, 4, 4) == idle, "Disabled splitter stood out more than an idle divider");
        Theme{Appearance{.highContrast = true, .colors = {.grayText = 0x577799}}}.apply(*splitter);
        require(pixel(app, panes, 4, 4) == 0x577799, "Contrast splitter lost the disabled system color");
    }
}

void progress_size() {
    auto bar = std::make_shared<ui::Progress>(L"Copy");
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    panel->add(bar);
    ElementTree tree(panel);
    tree.set_viewport({160, 100});
    const Theme theme{Appearance{}};
    for (bool ring : {false, true, false}) {
        theme.apply(*bar, ring ? shadcn::ProgressStyle::ring : shadcn::ProgressStyle::bar);
        tree.update_layout();
        require(bar->bounds().height == (ring ? 24 : 8), "Progress ignored the default size for its style");
    }
}

void pump(int delay) {
    auto clock = std::make_shared<Element>();
    ElementTree signals(clock);
    signals.set_viewport({1, 1});
    (void)signals.take_dirty_bounds();
    shadcn::detail::Motion wake{true};
    wake.request([&] { clock->invalidate(); }, delay);
    next_frame(signals);
}

void progress(Application& app) {
    auto bar = std::make_shared<ui::Progress>(L"Copy", 20, 80, 50);
    ElementTree tree(bar);
    tree.set_viewport({100, 12});
    const Theme look{Appearance{.animations = false}};
    look.apply(*bar);
    require(pixel(app, tree, 25, 6) == look.colors().primary &&
            pixel(app, tree, 70, 6) == 0xd1d1d1 &&
            pixel(app, tree, 98, 6) != look.colors().primary, "Progress fill or track");
    tree.set_viewport({40, 40});
    look.apply(*bar, shadcn::ProgressStyle::ring);
    require(pixel(app, tree, 38, 20) == look.colors().primary &&
            pixel(app, tree, 2, 20) != look.colors().primary, "Ring range or direction");
    bar->set_value(std::nullopt);
    require(pixel(app, tree, 20, 20) == look.colors().primary, "Stationary busy cue");
    for (auto style : {shadcn::ProgressStyle::bar, shadcn::ProgressStyle::ring}) {
        Theme{Appearance{}}.apply(*bar, style);
        (void)tree.take_dirty_bounds();
        pixel(app, tree, 20, 2);
        next_frame(tree);
        bar->set_enabled(false);
        pixel(app, tree, 20, 20);
        (void)tree.take_dirty_bounds();
        pump(64);
        require(!tree.take_dirty_bounds(), "Disabled busy progress kept requesting frames");
        bar->set_enabled(true);
        (void)tree.take_dirty_bounds();
        pixel(app, tree, 20, 2);
        next_frame(tree);
    }
    bar->set_value(20);
    require(pixel(app, tree, 20, 2) != look.colors().primary, "Busy motion ran into an empty ring");

    // The system highlight may be nearly as bright as window text.
    const Appearance hc{.highContrast = true, .colors = {.window = 0x131326, .windowText = 0xffffff,
        .buttonFace = 0x282828, .buttonText = 0xbbbbbb, .highlight = 0xffee32, .highlightText = 0}};
    const Theme contrast{hc};
    bar->set_value(50);
    contrast.apply(*bar);
    tree.set_viewport({100, 12});
    require(pixel(app, tree, 25, 6) == hc.colors.highlight && pixel(app, tree, 75, 6) == hc.colors.window &&
            pixel(app, tree, 75, 2) == hc.colors.windowText, "Contrast bar needs a hollow track");
    contrast.apply(*bar, shadcn::ProgressStyle::ring);
    tree.set_viewport({40, 40});
    require(pixel(app, tree, 38, 20) == hc.colors.highlight && pixel(app, tree, 2, 20) == hc.colors.window &&
            pixel(app, tree, 0, 20) > 0xaaaaaa, "Contrast ring needs a hollow track");
}

void switch_preview(Application& app) {
    const Appearance hc{.highContrast = true, .colors = {.buttonFace = 0x202020, .buttonText = 0xffffff,
        .highlight = 0x006080, .highlightText = 0xffff00}};
    auto toggle = std::make_shared<ui::Toggle>(L"Sync");
    Theme{hc}.apply(*toggle, shadcn::ToggleStyle::toggleSwitch);
    ElementTree tree(toggle);
    tree.set_viewport({160, 40});
    tree.pointer({PointerEvent::Kind::down, {13, 20}, PointerEvent::Button::left});
    tree.pointer({PointerEvent::Kind::move, {27, 20}, PointerEvent::Button::left});
    require(!toggle->checked() && pixel(app, tree, 13, 20) == hc.colors.highlight &&
            pixel(app, tree, 27, 20) == hc.colors.highlightText, "Switch colors lagged behind the drag");
    tree.key({VK_ESCAPE, true});
    tree.pointer({PointerEvent::Kind::up, {27, 20}, PointerEvent::Button::left});
    require(!toggle->checked() && pixel(app, tree, 27, 20) == hc.colors.buttonFace,
            "Cancelling the drag left the switch highlighted");
}

void disabled_rich_text(Application& app) {
    [&]<class Options>(Options options) {
        if constexpr (requires { options.richText; }) {
            options.richText = true;
            auto box = std::make_shared<TextBox>(options);
            box->set_rtf(R"({\rtf1\ansi{\colortbl;\red255\green0\blue0;}\cf1\fs36\b WWW})");
            Theme{Appearance{.dark = true}}.apply(*box);
            ElementTree tree(box);
            tree.set_viewport({220, 72});
            const auto ink = [&] {
                return pixel(app, tree, 6, 6, 96, 180, 60);
            };
            const auto enabled = ink();
            box->set_enabled(false);
            const auto dim = ink();
            require((dim >> 16) > (dim & 255) + 30 && (dim >> 16) < (enabled >> 16),
                    "Disabling rich text should dim the red text without recoloring it");
            Theme{Appearance{.highContrast = true, .colors = {.grayText = 0x00ff00}}}.apply(*box);
            const auto contrast = ink();
            require((contrast >> 16) > 220 && (contrast & 255) < 60, "High contrast hid the rich text");
        }
    }(TextBox::Options{});
}

void editing(Application& app) {
    TextBox::Options options{.name = L"Name", .maxLength = 16, .placeholder = L"Type a name"};
    auto box = std::make_shared<TextBox>(options, L"London");
    box->select(1, 3);
    const Theme theme{Appearance{.dark = true}};
    theme.apply(*box);
    require(box->text() == L"London" && box->selection().start == 1 && box->selection().end == 3 &&
            box->options().maxLength == 16, "Styling replaced the editor state");
    ElementTree tree(box);
    tree.set_viewport({200, 72});
    tree.set_background(theme.colors().card);
    require(pixel(app, tree, 150, 65) > theme.colors().card, "Dark input did not tint the card");
    tree.focus(box.get());
    require(pixel(app, tree, 100, 0) == theme.colors().ring &&
            pixel(app, tree, 100, 71) == theme.colors().ring, "The focus outline is missing");
    box->set_enabled(false);
    const auto edge = pixel(app, tree, 100, 71);
    require(edge < theme.colors().input && edge > pixel(app, tree, 100, 66), "Disabled outline");
    box->set_text(L"");
    require(box->options().placeholder == options.placeholder && box->text().empty(), "Hint became a value");
}

void scrollbars(Application& app) {
    for (auto axis : {layout::Axis::vertical, layout::Axis::horizontal}) {
        const bool vertical = axis == layout::Axis::vertical;
        auto view = std::make_shared<ui::ScrollView>(L"Files", axis, 100);
        auto content = std::make_shared<Element>();
        content->set_preferred_size({400, 400});
        view->set_content(content);
        Theme{Appearance{}}.apply(*view);
        ElementTree tree(view);
        tree.set_background(0xffffff);
        tree.set_viewport({100, 100});
        auto thumb = [&](float across) { return pixel(app, tree, vertical ? across : 10, vertical ? 10 : across); };
        const bool autoHide = shadcn::detail::auto_hide_scrollbars();
        require((thumb(97) == 0xffffff) == autoHide, "The idle scrollbar ignored the Windows preference");
        tree.pointer({PointerEvent::Kind::move, vertical ? layout::Point{96, 10} : layout::Point{10, 96}});
        (void)tree.take_dirty_bounds();
        require(thumb(94) == 0xffffff, "The scrollbar expanded in a single frame");
        const auto deadline = GetTickCount64() + 3000;
        do {
            next_frame(tree);
            require(GetTickCount64() < deadline, "Scrollbar did not expand");
        } while (thumb(94) == 0xffffff);
        if (vertical && autoHide) {
            // Hold the pointer still longer than the hide delay, without any paints.
            Theme{Appearance{}}.apply(*view);
            require(thumb(97) != 0xffffff, "The hovered scrollbar disappeared");
            pump(950);
            tree.pointer_leave();
            thumb(97);
            pump(250);
            require(thumb(97) != 0xffffff, "The fade started before the hold after leaving");
            const auto limit = GetTickCount64() + 3000;
            do {
                next_frame(tree);
                require(GetTickCount64() < limit, "The idle scrollbar did not fade");
            } while (thumb(97) != 0xffffff);
            // An eight-bit pixel can round to white before the curve reaches zero.
            // Finish the transition, then verify a settled paint asks for no more frames.
            pump(shadcn::detail::fast);
            require(thumb(97) == 0xffffff, "The scrollbar returned without input");
            (void)tree.take_dirty_bounds();
            pump(64);
            require(!tree.take_dirty_bounds(), "An idle scrollbar kept scheduling repaint");
        }
        tree.pointer_leave();
        Theme{Appearance{.animations = false}}.apply(*view);
        require(thumb(94) == 0xffffff && thumb(97) != 0xffffff, "Reduced motion hid the thin scrollbar");
    }
}

void popup_row_focus(Application& app, const Theme& theme, const ui::Items& items) {
    auto field = std::make_shared<ui::Dropdown>(L"City", items);
    field->set_selected(0);
    auto stack = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    stack->add(field);
    ElementWindow window(app, L"Popup", 180, 230, std::make_shared<ui::PopupHost>(stack));
    theme.apply(*field);
    auto& tree = window.elements();
    tree.set_viewport({180, 230});
    tree.update_layout();
    tree.focus(field.get());
    SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
    require(field->open(), "Dropdown did not open");
    const auto& popup = field->popup();
    auto check = [&](std::size_t current) {
        tree.update_layout();
        require(popup.current() == current, "Wrong current row");
        const auto b = popup.viewport_bounds();
        for (UINT dpi : {96u, 192u}) {
            for (std::size_t i : {0u, 1u}) {
                const auto y = b.y + popup.row_bounds(i).y;
                const auto edge = pixel(app, tree, b.x + 70, y, dpi);
                require(edge == (i == current ? 0xffffffu : 0x404040u),
                        "The popup focus cue did not follow the current row over opaque content");
            }
        }
    };
    check(0);
    SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
    check(1);
    SendMessageW(window.hwnd(), WM_KEYDOWN, VK_ESCAPE, 0);
    require(!field->expanded() && field->selected() == 0, "Escape committed the preview");
}

void dropdown_size(Application&) {
    auto measure = [](const wchar_t* name, float scale) {
        auto field = std::make_shared<ui::Dropdown>(name, ui::Items::strings({L"Small"}));
        field->set_selected(0);
        field->set_preferred_size({120, 32});
        Theme{Appearance{.textScale = scale}}.apply(*field);
        ElementTree tree(field);
        tree.set_viewport({800, 200});
        tree.update_layout();
        const auto selected = field->desired_size();
        if (*name) {
            field->set_selected({});
            tree.update_layout();
            require(field->desired_size().width > selected.width, "Clearing the selection clipped the placeholder");
            field->set_selected(0);
            tree.update_layout();
            require(field->desired_size().width == selected.width, "The hidden placeholder kept its width");
            field->set_items(ui::Items::strings({L"Large"}));
            tree.update_layout();
            require(field->desired_size().width > selected.width, "Replacing items clipped the placeholder");
        }
        return selected;
    };
    constexpr auto name = L"Choose the document typography";
    const auto normal = measure(name, 1);
    const auto large = measure(L"", 2.25f);
    require(large.width > normal.width, "The minimum dropdown width ignored text scaling");
    require(normal.width == 120 && large.width == measure(name, 2.25f).width,
            "An accessible name widened the selected field");
    require(large.height > normal.height && large.height >= 48,
            "A dropdown without a name clipped its scaled selection");
}

void row_focus(Application& app) {
    const Theme theme{Appearance{.highContrast = true, .colors = {.window = 0, .windowText = 0xffffff,
        .buttonFace = 0, .buttonText = 0xffffff, .highlight = 0x003399, .highlightText = 0xffffff}}};
    auto items = ui::Items::strings({L"London", L"Paris"});
    items.content = [](std::size_t) {
        return std::make_shared<Panel>([](ScopedSurfaceDraw& draw, layout::Size size) {
            draw.context()->FillRectangle({0, 0, size.width, size.height}, draw.solid_brush(0x404040));
        });
    };
    [&](const auto& list) {
        ElementWindow window(app, L"Rows", 200, 100, list);
        theme.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 96});
        tree.focus(list.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_HOME, 0);
        require(list->focus_visible() && list->current() == 0, "The first row did not become current");
        if constexpr (requires { list->set_row_renderer({}, {}); }) {
            require(pixel(app, tree, 70, 0) == 0xffffff && pixel(app, tree, 70, 20) == 0x404040,
                    "Opaque content covered the current row's focus ring");
            SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
            require(list->current() == 1 && pixel(app, tree, 70, 0) == 0x404040 &&
                    pixel(app, tree, 70, 40) == 0xffffff, "The focus ring did not follow the current row");
            popup_row_focus(app, theme, items);
            list->set_row_renderer({});
            require(pixel(app, tree, 70, 40) == 0x404040, "Replacing the row renderer kept the theme's focus ring");
            theme.apply(*list);
        }
        list->set_items(ui::Items::strings({L"London"}));
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_HOME, 0);
        require(pixel(app, tree, 70, 0) == 0xffffff, "A row without content lost its focus ring");
    }(std::make_shared<ui::List>(L"Cities", items, 40, 96));
}

void rows(Application& app) {
    const Theme theme{Appearance{.animations = false}};
    auto list = std::make_shared<ui::List>(L"Cities",
        ui::Items{10000, [](std::size_t i) { return std::to_wstring(i); }}, 48, 144);
    list->select(0);
    theme.apply(*list);
    ElementTree tree(list);
    tree.set_viewport({240, 144});
    tree.set_background(theme.colors().background);
    require(pixel(app, tree, 120, 24) == theme.colors().accent &&
            list->realized_count() < 10, "Selection fill or virtualization");
    tree.pointer({PointerEvent::Kind::move, {16, 72}});
    const auto hover = pixel(app, tree, 120, 72);
    require(hover != theme.colors().accent && hover != theme.colors().background, "Hover resembles selection");
    tree.pointer_leave();
    list->set_items(ui::Items::strings({L"London", L"Prague"}));
    list->select(1);
    require(pixel(app, tree, 120, 72) == theme.colors().accent, "Selection after replacing rows");
    Theme{Appearance{.highContrast = true,
        .colors = {.window = 0x111111, .windowText = 0xffffff, .buttonFace = 0xffffff, .buttonText = 0}}}.apply(*list);
    tree.set_background(0x111111);
    require(pixel(app, tree, 16, 6, 96, 100, 36) > 0xaaaaaa, "Contrast list label on the window surface");
    theme.apply(*list);
    app.graphics().recreate();
    require(pixel(app, tree, 120, 72) == theme.colors().accent, "Selection after device loss");
}

void popups(Application& app) {
    auto palette = shadcn::ColorScheme::dark();
    palette.popoverForeground = 0xe0efff;
    const Theme theme{Appearance{.dark = true, .animations = false}, palette};
    auto picker = std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"System", L"Light", L"Dark"}));
    theme.apply(*picker);
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    panel->add(picker);
    ElementTree tree(std::make_shared<ui::PopupHost>(panel));
    tree.set_viewport({200, 260});
    tree.update_layout();
    const auto before = pixel(app, tree, 120, 0);
    require(picker->open(), "Empty dropdown did not open");
    const auto checked = [&](int i) {
        const auto bounds = picker->popup().viewport_bounds();
        return pixel(app, tree, bounds.x + bounds.width - 21, bounds.y + 32 * i + 10, 96, 14, 12) > 0xaaaaaa;
    };
    require(!checked(0), "An empty dropdown showed a check mark");
    picker->close();
    picker->set_selected(0);
    require(before == theme.colors().input && pixel(app, tree, 120, 0) == before, "Dropdown frame shifted on selection");
    require(picker->open(), "Dropdown did not open");
    const auto b = picker->popup().viewport_bounds();
    require(b.x == 0 && b.width == picker->bounds().width && b.y == 40 && b.height == 96 && picker->focused(),
            "The popup should match its field and retain the top inset");
    require(pixel(app, tree, 3, 56) == palette.popover && pixel(app, tree, 4, 56) == palette.accent &&
            pixel(app, tree, 195, 56) == palette.accent && pixel(app, tree, 196, 56) == palette.popover,
            "The selected row lost its side insets");
    tree.key({VK_DOWN, true});
    require(checked(0) && !checked(1), "Moving the preview changed the check mark");
    picker->set_selected(2);
    require(!checked(0) && checked(2), "A programmatic selection left the old check mark");
    picker->set_selected(0);
    tree.key({VK_ESCAPE, true});
    require(!picker->expanded() && picker->selected() == 0, "Escape committed the preview");
    picker->open();
    tree.key({VK_DOWN, true});
    tree.key({VK_RETURN, true});
    require(picker->selected() == 1, "Enter did not accept the selection");
    auto redirect = picker->on_selection([&](auto value) {
        if (value == 0) { picker->set_selected(2); }
    });
    theme.apply(*picker);
    picker->set_selected(0);
    require(picker->open() && picker->selected() == 2 && checked(2) && !checked(0),
            "An earlier handler redirected the selection but the menu kept the original check mark");
    picker->close();
    Theme{Appearance{.textScale = 1.5f}}.apply(*picker);
    tree.update_layout();
    require(picker->desired_size().width >= 168, "Dropdown width did not scale");
    theme.apply(*picker);
    auto trigger = std::make_shared<ui::Menu>(L"Additional commands", ui::Items::strings({L"Copy"}));
    Theme{Appearance{.highContrast = true, .colors = {.window = 0x111111, .windowText = 0xffffff,
        .buttonFace = 0xffffff, .buttonText = 0, .highlight = 0x003399, .highlightText = 0xffffff}}}.apply(*trigger);
    ElementTree button(trigger);
    button.set_viewport({250, 40});
    require(pixel(app, button, 120, 0) != 0xffffff && pixel(app, button, 196, 16) == 0xffffff &&
            trigger->desired_size().width > 150, "Menu outline, measurement or contrast face");
    button.pointer({PointerEvent::Kind::move, {100, 16}});
    require(pixel(app, button, 196, 16) == 0x003399, "High contrast menu hover");
    ui::ContextMenu menu(L"Edit", ui::Items::strings({L"Copy"}));
    theme.apply(menu);
    auto editor = std::make_shared<TextBox>(TextBox::Options{.name = L"Filter"});
    ElementWindow window(app, L"Search", 200, 120, editor);
    ui::AutoSuggest suggestions(window, editor, [](std::wstring, ui::AutoSuggest::Reply send) { send({L"London"}); });
    theme.apply(suggestions);
    require(picker->popup().tokens().background == theme.colors().popover &&
            suggestions.popup().tokens().background == theme.colors().popover &&
            suggestions.popup().tokens().foreground == palette.popoverForeground, "Popup surface role");
}

void window_theme(Application& app) {
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    auto title = std::make_shared<Text>(L"shadcn/ui", Text::Style{.wrap = true});
    auto button = std::make_shared<ui::Button>(L"Apply", [] {});
    panel->add(title);
    panel->add(button);
    ElementWindow window(app, L"Theme", 260, 140, panel);
    Theme theme{Appearance{.dark = true, .textScale = 1.25f}};
    theme.apply(window);
    require(button->tokens() == theme.tokens() && title->style().fontSize == 20, "Tree styling");
    theme.apply(*title, shadcn::TextStyle::headline);
    require(title->style().fontSize == 37.5f && title->style().wrap &&
            title->style().foreground == theme.colors().foreground, "Headline or application wrapping");
    Theme{Appearance{.highContrast = true, .colors = {.windowText = 0x258799}}}.apply(window);
    require(title->style().foreground == 0x258799, "High contrast text");

    auto save = std::make_shared<ui::Button>(L"Save", [] {});
    ElementWindow pane(app, L"Pane", 120, 60, save, window.hwnd());
    theme.apply(pane);
    require(save->tokens() == theme.tokens(), "Child window styling");
}

template<class Menu = ui::ContextMenu>
void menu_size([[maybe_unused]] Application& app) {
    if constexpr (requires(Menu& menu) { menu.set_measure({}); }) {
        ElementWindow owner(app, L"Menu size", 240, 160, std::make_shared<Element>());
        owner.show(SW_SHOWNORMAL);
        UpdateWindow(owner.hwnd());
        auto items = ui::Items::strings({L"Print", L"", L"Settings"});
        items.separator = [](std::size_t i) { return i == 1; };
        items.label = [label = items.label](std::size_t i) {
            require(i != 1, "Menu measured a separator label");
            return label(i);
        };
        Menu menu(L"Commands", items);
        const auto size = [&] {
            require(menu.show(owner, {10, 10}), "Context menu did not open");
            const auto row = menu.list().row_bounds(0);
            if (!items.height) {
                require(menu.list().row_bounds(1).height == ui::List::separatorHeight, "Menu resized a separator");
            }
            menu.close();
            return row;
        };
        Theme{Appearance{}}.apply(menu);
        const auto normal = size();
        const Theme large{Appearance{.textScale = 2.25f}};
        large.apply(menu);
        const auto scaled = size();
        require(scaled.height > normal.height, "Menu rows did not grow with the text");
        items.accelerator = [](std::size_t) { return std::wstring{L"Ctrl+F12"}; };
        menu.set_items(items);
        const auto shortcut = size();
        require(shortcut.width > scaled.width, "Menu did not reserve shortcut space");
        items.checked = [](std::size_t) { return true; };
        menu.set_items(items);
        const auto checked = size();
        require(checked.width > shortcut.width, "Menu did not reserve the check column");
        items.level = [](std::size_t) { return std::size_t{1}; };
        menu.set_items(items);
        require(size().width > checked.width, "Menu did not reserve tree indentation");
        items.height = [](std::size_t) { return 28.f; };
        menu.set_items(items);
        require(size().height == 28, "The theme replaced an explicit row height");
    }
}

void desktop(Application& app) {
    const Theme theme{Appearance{}};
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::canvas});
    auto field = std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"Light", L"Dark", L"System"}));
    field->set_preferred_size({160, 64});
    field->set_offset({20, 32});
    field->set_selected(1);
    panel->add(field);
    ElementWindow window(app, L"Select menus", 260, 300, panel);
    theme.apply(window);
    window.show(SW_SHOWNORMAL);
    UpdateWindow(window.hwnd());
    for (bool enabled : {true, false}) {
        Theme{Appearance{.dark = enabled, .animations = enabled}}.apply(*field);
        require(window.focus_element(*field) && field->open(), "Opening a detached popup");
        auto* popup = field->popup_window();
        require(popup && popup->is_open() && field->focused(), "Popup lost keyboard ownership");
        const auto frameRoot = popup->composition_target().root().Parent();
        require(frameRoot != nullptr, "Missing popup underlay");
        const auto surface = frameRoot.Children().First().Current().as<composition::SpriteVisual>();
        const auto fill = surface.Brush().as<composition::CompositionColorBrush>().Color();
        const auto rgb = (std::uint32_t(fill.R) << 16) | (std::uint32_t(fill.G) << 8) | fill.B;
        require(rgb == field->popup().tokens().background, "Reopening kept the previous popup color");
        const auto list = field->popup().viewport_bounds();
        const auto frame = popup->client_bounds();
        require(std::abs(frame.width - field->bounds().width) <= 1 && std::abs(frame.height - 104) <= 1 &&
                list.x == 0 && list.y == 4 && std::abs(list.height - 96) <= 1, "Detached popup geometry");
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_ESCAPE, 0);
        require(!field->expanded() && field->selected() == 1, "Escape accepted an uncommitted selection");
    }
    ui::ContextMenu menu(L"Commands", ui::Items::strings({L"Copy", L"Paste"}), 48);
    theme.apply(menu);
    require(menu.show(window, {20, 80}) && menu.list().tokens().background == theme.colors().popover,
            "Menu did not inherit the popup surface");
    menu.close();
}
}

int main(int argc, char** argv) try {
    const std::string_view mode = argc > 1 ? argv[1] : "";
    Application app{mode == "--warp" || mode == "--desktop-warp"};
    if (mode.starts_with("--desktop")) {
        menu_size(app);
        desktop(app);
        app.close();
        return 0;
    }
    motion();
    motion_lifetime();
    buttons(app);
    keyboard_focus(app);
    scrolling_focus(app);
    choices(app);
    ranges(app);
    progress_size();
    progress(app);
    switch_preview(app);
    disabled_rich_text(app);
    editing(app);
    scrollbars(app);
    dropdown_size(app);
    row_focus(app);
    rows(app);
    popups(app);
    window_theme(app);
    app.close();
    return 0;
} catch (const winrt::hresult_error& error) {
    std::wcerr << error.message().c_str() << L'\n';
    return 1;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
