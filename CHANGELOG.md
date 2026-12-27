# Changelog

## 0.1.1 - 2026-12-27

Upgrade from 0.1.0 for fresh installs. Its pinned Composia revision is no longer available.

- Keep idle scrollbars visible when Windows is set to always show them.
- Show keyboard focus over scrolling content and on lists without a selection.
- Match popup and trigger widths and improve progress sizing and contrast.
- Update dark choices, disabled sliders and splitters.
- Use Composia 21fb0ca for source builds and vcpkg. Build the overlay from its checkout.
- Allow `Theme::apply` to style child windows.

## 0.1.0 - 2026-12-26

- Add `Composia::Shadcn` with light and dark Neutral palettes, text scaling,
  system contrast colors and reduced motion.
- Style buttons, checkboxes, switches, radio groups, sliders, splitters, progress
  indicators, text fields, virtual lists, scrollbars, dropdowns, menus and suggestions.
- Add an interactive gallery for settings, tasks and progress.
- Package the theme and Composia as vcpkg overlays.
