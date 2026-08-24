# Unreal Search Everywhere

Keyboard-first unified search for the Unreal Editor.

Search Everywhere combines project assets, actors in the current editor world, executable editor actions, Console commands/CVars, and Editor/Project settings properties in one popup.

## Usage

- Press `Ctrl+T` to open the search popup.
- Use the `All`, `Asset`, `Actions`, `Settings`, `Console`, and `Level Actor` tabs to limit the result kind.
- Distinguish asset, action, settings, console, and level actor results by their row icons.
- Press `Tab` to move to the next result-kind tab or `Shift+Tab` to move to the previous one, whether the search input or result list owns focus.
- Type to filter by name, class, path, description, command context, or settings metadata.
- Read Action and Settings subtitles as breadcrumbs such as `Edit > Configuration` or `Project Settings > Engine > General Settings`.
- Use `Up` and `Down` to move through results.
- Use `Page Up` and `Page Down` to move by one visible page; navigation stops at the first or last result.
- Press `Enter` to close the search popup and then open an asset, select and focus an actor, run an editor action or Console input, or open the owning settings section.
- Press `Shift+Enter` on an asset to locate it in the Content Browser.
- Press `Escape` to close the popup.
- Clicking back into the editor dismisses the popup and restores editor focus, so `Ctrl+T` can reopen it immediately.

The default chord is registered as a normal Unreal Editor command, so it can be remapped in Editor Preferences. Search Everywhere handles its active chord globally before context-specific editor commands.

## Requirements

- Unreal Engine 5.8.1
- A C++ Unreal project

## Installation

Clone this repository, or add it as a Git submodule, at:

```text
<Project>/Plugins/SearchEverywhere
```

Enable the `SearchEverywhere` plugin, regenerate the project files, and rebuild the project's Editor target.

## Verification

The plugin includes the `SearchEverywhere.Providers.Discovery` Editor automation test. It verifies all provider kinds, actor selection, settings-section navigation and repeated Project Settings tab closure, top-menu and editor-tab action wiring (including Plugins), Console execution, result-kind filters, popup focus restoration, and actual Slate keyboard navigation and shortcut dispatch without saving temporary test content.

## Naming

- Repository: `unreal-search-everywhere`
- Unreal plugin and module: `SearchEverywhere`
