# TuneUI

TuneUI is a C++20 retained-mode UI library built on GLFW and OpenGL. The current
work-in-progress architecture uses JSON project/page files as the persistent UI
configuration, converts document nodes into a separate runtime widget tree, and
renders that tree through the TuneUI renderer.

## Current capabilities

- JSON project manifest and separately stored page documents
- Structural validation and project-root-confined resource references
- Document revisions and `ChangeSet` tracking for document mutations
- Widget type registry and JSON-to-runtime `WidgetFactory`
- Built-in `Panel`, `Label`, and `Button` widget descriptors
- Absolute, horizontal, and vertical layout foundations
- Solid-color rectangle rendering for widgets with a `background` property

Text rendering, input-driven button behavior, runtime reconciliation/hot reload,
and the socket debugger are not implemented yet.

## Build

The current project targets MinGW-w64 GCC on Windows. Configure with Ninja:

```powershell
cmake -S . -B build -G Ninja -DTUNEUI_BUILD_EXAMPLES=ON -DTUNEUI_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Run the visual demo

The repository has one maintained example, `tuneui_demo`. It loads the real
`ui/project.json` manifest and `ui/pages/main.json` page, creates the runtime
widget tree with `WidgetRegistry` and `WidgetFactory`, then renders it in an
OpenGL window.

```powershell
.\build\examples\tuneui_demo.exe
```

For a finite display smoke test:

```powershell
.\build\examples\tuneui_demo.exe --frames 3
```

See [examples/README.md](examples/README.md) for command-line options and
[docs/JSON_FORMAT.md](docs/JSON_FORMAT.md) for the document format.


## Phase 4: text rendering

TuneUI now includes `Font` and `FontManager` (`<tuneui/render/Font.h>`). A font
loads a TrueType file into a 512×512 bitmap atlas using stb_truetype. The initial
implementation supports printable ASCII, newline/tab handling, width-based
line wrapping, text measurement, and cached fonts by ID. Built-in `Label` and
`Button` widgets render their `text` property when a font is passed to
`renderWidgetTree`. `Label` supports `fontSize`, `color`, and `textAlign`
(`left`, `center`, `right`); `Button` supports `fontSize` and `textColor`.

UTF-8 shaping, CJK glyph ranges, font fallback, and advanced paragraph layout
are not part of this phase.


## Pointer interaction

TuneUI now includes a frame-based `InputDispatcher` for Button hover, press, release,
and runtime click callbacks. See `docs/INPUT_AND_INTERACTION.md`.
