#include <composia/Shadcn.hpp>
#include <composia/Application.hpp>
#include <composia/Controls.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/Panel.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/Text.hpp>
#include <algorithm>
#include <cmath>

using namespace composia;
namespace ui = composia::controls;
using shadcn::ButtonStyle;
using shadcn::TextStyle;

namespace {
using Kind = ElementLayout::Kind;
using Axis = layout::Axis;
using Align = layout::Align;

class Columns final : public Element {
public:
    Columns() : Element({.kind = Kind::grid, .gap = 20, .columns = 2}) { observe_layout(); }
    void set_scale(float scale) { minimum_ = 360 * scale; update(); }
private:
    void on_layout_updated() override { update(); }
    void update() {
        const std::size_t count = bounds().width < 2 * minimum_ + 20 ? 1 : 2;
        set_layout({.kind = Kind::grid, .gap = 20, .columns = count});
    }
    float minimum_{360};
};

auto row(float gap = 10) {
    return std::make_shared<Element>(ElementLayout{.kind = Kind::flex, .axis = Axis::horizontal,
        .gap = gap, .crossAlign = Align::center});
}

auto stack(float gap) {
    return std::make_shared<Element>(ElementLayout{.kind = Kind::stack, .gap = gap});
}

int gallery(Application& app, int show, bool smoke) {
    auto page = std::make_shared<Element>(ElementLayout{.kind = Kind::stack, .gap = 20,
        .padding = layout::Insets::all(32)});
    auto scroll = std::make_shared<ui::ScrollView>(L"Component gallery");
    scroll->set_content(page);
    std::vector<std::pair<std::shared_ptr<Text>, TextStyle>> labels;
    auto text = [&](std::wstring value, TextStyle role) {
        auto label = std::make_shared<Text>(std::move(value), Text::Style{.wrap = true});
        labels.emplace_back(label, role);
        return label;
    };

    auto header = row(14);
    auto logo = std::make_shared<Panel>(Panel::Painter{});
    logo->set_preferred_size({40, 40});
    logo->set_flex_shrink(false);
    auto heading = stack(2);
    heading->set_flex_grow(1);
    heading->add(text(L"shadcn/ui", TextStyle::headline));
    heading->add(text(L"Composia control gallery", TextStyle::muted));
    auto mode = std::make_shared<ui::Dropdown>(L"Appearance", ui::Items::strings({L"System", L"Light", L"Dark"}));
    mode->set_selected(0);
    mode->set_preferred_size({124, 36});
    header->add(logo);
    header->add(heading);
    header->add(mode);
    page->add(header);

    std::vector<std::shared_ptr<Panel>> cards;
    auto card = [&](std::wstring title, std::wstring description) {
        auto block = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{.kind = Kind::flex, .gap = 16,
            .padding = layout::Insets::all(24)});
        auto top = stack(4);
        top->add(text(std::move(title), TextStyle::title));
        top->add(text(std::move(description), TextStyle::muted));
        block->add(top);
        cards.push_back(block);
        return block;
    };
    auto columns = std::make_shared<Columns>();
    page->add(columns);

    auto project = card(L"Project settings", L"Edit the name and access for this project.");
    columns->add(project);
    auto name = std::make_shared<TextBox>(TextBox::Options{.name = L"Project name", .maxLength = 60,
        .placeholder = L"Enter a name"}, L"Studio website");
    auto environment = std::make_shared<ui::Dropdown>(L"Environment",
        ui::Items::strings({L"Development", L"Preview", L"Production"}));
    environment->set_selected(1);
    auto property = [&](const wchar_t* title, const std::shared_ptr<Element>& control) {
        auto field = stack(6);
        field->add(text(title, TextStyle::label));
        field->add(control);
        project->add(field);
    };
    property(L"Project name", name);
    property(L"Environment", environment);
    auto access = std::make_shared<ui::RadioGroup>(L"Visibility", std::vector<std::wstring>{L"Private", L"Team", L"Public"},
                                                   1, Axis::horizontal);
    for (const auto& option : access->children()) { option->set_flex_grow(1); }
    property(L"Visibility", access);
    auto sync = std::make_shared<ui::Toggle>(L"Automatic backups", true);
    project->add(sync);
    struct Settings {
        std::wstring name;
        ui::List::Index environment;
        std::size_t access;
        bool sync;
    };
    auto current = [&] { return Settings{name->text(), environment->selected(), access->selected(), sync->checked()}; };
    auto saved = current();
    auto status = text(L"", TextStyle::muted);
    auto clear = [&](auto...) { status->set_text(L""); };
    auto edited = name->on_text_changed([&] {
        // A programmatic revert can post this notification after showing its status.
        if (name->text() != saved.name) { clear(); }
    });
    auto switched = environment->on_selection(clear);
    auto selected = access->on_selection(clear);
    auto toggled = sync->on_change(clear);
    auto save = std::make_shared<ui::Button>(L"Save changes", [&] {
        saved = current();
        status->set_text(L"Saved");
    });
    auto reset = std::make_shared<ui::Button>(L"Revert", [&] {
        name->set_text(saved.name);
        environment->set_selected(saved.environment);
        access->select(saved.access);
        sync->set_checked(saved.sync);
        status->set_text(L"Reverted");
    });
    auto actions = row();
    actions->add(save);
    actions->add(reset);
    actions->add(status);
    project->add(actions);

    auto tasks = card(L"Task list", L"Add a task or select one to remove it.");
    columns->add(tasks);
    std::vector<std::wstring> items{L"Review the brief", L"Choose typography", L"Design the home page",
                                    L"Test the mobile layout", L"Publish the preview"};
    auto list = std::make_shared<ui::List>(L"Tasks", ui::Items::strings(items), 36, 180);
    list->set_preferred_size({80, 180});
    list->select(1);
    auto field = std::make_shared<TextBox>(TextBox::Options{.name = L"Task", .maxLength = 80,
        .placeholder = L"New task"});
    field->set_flex_grow(1);
    auto add = std::make_shared<ui::Button>(L"Add task", [&] {
        const auto value = field->text();
        if (value.find_first_not_of(L" \t") == std::wstring::npos) { field->request_focus(); return; }
        items.push_back(value);
        list->set_items(ui::Items::strings(items));
        list->select(items.size() - 1);
        list->reveal(items.size() - 1);
        field->set_text(L"");
        field->request_focus();
    });
    add->set_flex_shrink(false);
    auto entry = row(8);
    entry->add(field);
    entry->add(add);
    tasks->add(entry);
    auto frame = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{.padding = layout::Insets::all(5)});
    frame->add(list);
    frame->set_flex_grow(1);
    tasks->add(frame);
    auto count = text(L"", TextStyle::muted);
    count->set_flex_grow(1);
    auto next = std::make_shared<ui::Button>(L"Next", [&] {
        if (items.empty()) { return; }
        const auto i = (list->selected().value_or(items.size() - 1) + 1) % items.size();
        list->select(i);
        list->reveal(i);
    });
    std::shared_ptr<ui::Button> remove;
    auto refresh = [&] {
        count->set_text(std::to_wstring(items.size()) + (items.size() == 1 ? L" task" : L" tasks"));
        remove->set_enabled(list->selected().has_value());
        next->set_enabled(items.size() > 1);
    };
    remove = std::make_shared<ui::Button>(L"Remove", [&] {
        if (const auto i = list->selected()) {
            items.erase(items.begin() + *i);
            ui::List::Index nextRow;
            if (!items.empty()) { nextRow = std::min(*i, items.size() - 1); }
            list->replace_items(ui::Items::strings(items), nextRow);
            refresh();
            if (items.empty()) { field->request_focus(); }
        }
    });
    auto selection = list->on_selection([&](auto) { refresh(); });
    refresh();
    auto taskActions = row(8);
    taskActions->add(count);
    taskActions->add(next);
    taskActions->add(remove);
    tasks->add(taskActions);

    auto progress = card(L"Progress", L"Drag the slider to update both indicators.");
    page->add(progress);
    auto slider = std::make_shared<ui::Slider>(L"Progress", 0, 100, 65);
    slider->set_flex_grow(1);
    auto percent = text(L"65%", TextStyle::label);
    auto busy = std::make_shared<ui::Toggle>(L"Indeterminate");
    auto bar = std::make_shared<ui::Progress>(L"Linear progress", 0, 100, 65);
    bar->set_preferred_size({48, 8});
    bar->set_flex_grow(1);
    auto ring = std::make_shared<ui::Progress>(L"Circular progress", 0, 100, 65);
    ring->set_preferred_size({26, 26});
    ring->set_flex_shrink(false);
    auto restart = std::make_shared<ui::Button>(L"Reset", [&] {
        busy->set_checked(false);
        slider->set_value(0);
    });
    auto input = row(12);
    input->add(slider);
    input->add(percent);
    auto output = row(16);
    output->add(ring);
    output->add(bar);
    auto lines = std::make_shared<Columns>();
    lines->add(input);
    lines->add(output);
    progress->add(lines);
    auto options = row();
    busy->set_flex_grow(1);
    options->add(busy);
    options->add(restart);
    progress->add(options);
    auto update = [&] {
        const auto value = busy->checked() ? std::nullopt : std::optional{slider->value()};
        bar->set_value(value);
        ring->set_value(value);
        percent->set_text(std::to_wstring(std::lround(slider->value())) + L"%");
    };
    auto tracked = slider->on_change([&](double) { update(); });
    auto changed = busy->on_change([&](bool) { update(); });

    ElementWindow window(app, L"Composia · shadcn/ui", 932, 804, std::make_shared<ui::PopupHost>(scroll));
    auto restyle = [&] {
        auto appearance = app.appearance();
        if (mode->selected() != 0) { appearance.dark = mode->selected() == 2; }
        const shadcn::Theme theme{appearance};
        const auto colors = theme.colors();
        theme.apply(window);
        auto cardColors = colors;
        cardColors.foreground = colors.cardForeground;
        const shadcn::Theme cardTheme{appearance, cardColors};
        for (const auto& [label, role] : labels) {
            (label->parent() == heading.get() ? theme : cardTheme).apply(*label, role);
        }
        theme.apply(*reset, ButtonStyle::outline);
        theme.apply(*add, ButtonStyle::secondary);
        theme.apply(*next, ButtonStyle::ghost);
        theme.apply(*remove, ButtonStyle::destructive);
        theme.apply(*restart, ButtonStyle::link);
        theme.apply(*sync, shadcn::ToggleStyle::toggleSwitch);
        theme.apply(*ring, shadcn::ProgressStyle::ring);
        for (auto* grid : {columns.get(), lines.get()}) { grid->set_scale(appearance.textScale); }
        auto border = [colors](float radius, bool filled) {
            return [colors, radius, filled](ScopedSurfaceDraw& draw, layout::Size s) {
                if (s.width <= 1 || s.height <= 1) { return; }
                const D2D1_ROUNDED_RECT shape{{.5f, .5f, s.width - .5f, s.height - .5f}, radius, radius};
                auto* dc = draw.context().get();
                if (filled) { dc->FillRoundedRectangle(shape, draw.solid_brush(colors.card)); }
                dc->DrawRoundedRectangle(shape, draw.solid_brush(colors.border));
            };
        };
        for (auto& panel : cards) { panel->set_painter(border(14, true)); }
        frame->set_painter(border(8, false));
        logo->set_painter([colors](ScopedSurfaceDraw& draw, layout::Size size) {
            auto* dc = draw.context().get();
            const float y = size.height / 2;
            dc->FillRoundedRectangle({{0, y - 20, 40, y + 20}, 10, 10}, draw.solid_brush(colors.primary));
            auto ink = draw.solid_brush(colors.primaryForeground);
            dc->DrawLine({10, y + 10}, {30, y - 10}, ink, 2);
            dc->DrawLine({20, y + 10}, {30, y}, ink, 2);
        });
    };
    auto modeChanged = mode->on_selection([&](ui::List::Index) { restyle(); });
    auto systemChanged = app.on_appearance_changed([&](const Appearance&) { restyle(); });
    restyle();
    if (smoke) {
        window.elements().set_viewport({410, 680});
        window.elements().update_layout();
        if (tasks->bounds().y <= project->bounds().y) { return 1; }
        window.elements().set_viewport({932, 804});
        window.elements().update_layout();
        if (app.appearance().textScale <= 1.1f && tasks->bounds().x <= project->bounds().x) { return 1; }
        const auto press = [&](const auto& button) {
            auto& tree = window.elements();
            tree.focus(button.get());
            tree.key({VK_SPACE, true});
            tree.key({VK_SPACE, false});
        };
        name->set_text(L"Saved name");
        press(save);
        name->set_text(L"Unsaved name");
        press(reset);
        if (name->text() != L"Saved name") { return 1; }
        field->set_text(L"Test task");
        press(add);
        if (items.size() != 6 || list->selected() != 5 || !field->text().empty()) { return 1; }
        press(remove);
        if (!remove->focused()) { return 1; }
        press(next);
        if (items.size() != 5 || list->selected() != 0) { return 1; }
        for (auto i : {1, 2}) {
            mode->set_selected(i);
            busy->set_checked(true);
            slider->set_value(i * 30);
            if (bar->value() || ring->value()) { return 1; }
            (void)window.snapshot({0, 0, 932, 804});
            busy->set_checked(false);
            if (bar->value() != slider->value() || ring->value() != slider->value()) { return 1; }
            (void)window.snapshot({0, 0, 932, 804});
        }
        return 0;
    }
    window.show(show);
    return app.run();
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int show) try {
    const std::wstring_view mode{args};
    Application app{mode == L"--smoke-warp"};
    const int result = gallery(app, show, mode == L"--smoke" || mode == L"--smoke-warp");
    app.close();
    return result;
} catch (...) {
    LOG_CAUGHT_EXCEPTION();
    return 1;
}
