# Changelog

## 0.1.4 - 2026-12-29

- Size context menus to fit the current labels, shortcuts and Windows text size.
- Preserve rich text formatting when a text box is disabled.
- Size dropdowns for scaled text. Measure the placeholder only when it is visible.
- Update high-contrast switch colors as the thumb moves during a drag.
- Stop requesting animation frames while indeterminate progress is disabled.
- Refresh the background of a reused dropdown window after an appearance change.
- Detect mismatched Composia headers when loading the installed CMake package.

## 0.1.3 - 2026-12-29

- Keep the current row's focus cue above opaque content. This uses the second
  renderer in `List::set_row_renderer`. Supplying your own row renderer also
  replaces the focus cue.
- Use Composia `93e7dd8` for CMake and vcpkg. If you provide your own SDK,
  update it to that revision, then rebuild the theme and your app.

## 0.1.2 - 2026-12-27

- Keep the viewport focus ring above opaque content when the scrollbar
  is hidden or the content fits. Lists use this ring until a row is current.
- Use Composia `0f6d45e` for CMake and vcpkg. If you provide your own SDK,
  update it to a revision with `ScrollView::set_overlay_renderer`, then rebuild
  the theme and your app.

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
