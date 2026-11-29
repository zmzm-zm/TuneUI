# TuneUI Demo

There is one maintained example: `tuneui_demo`. It exercises the current public
JSON-to-runtime-to-render path instead of maintaining separate legacy platform,
renderer, page, and placeholder widget examples.

From the repository root:

```powershell
cmake -S . -B build -G Ninja -DTUNEUI_BUILD_EXAMPLES=ON -DTUNEUI_BUILD_TESTS=ON
cmake --build build --target tuneui_demo
.\build\examples\tuneui_demo.exe
```

The demo loads `ui/project.json`, resolves `ui/pages/main.json`, creates a runtime
widget tree through `WidgetRegistry` and `WidgetFactory`, then renders it with
`renderWidgetTree` and the OpenGL renderer. The sample demonstrates solid-color Panel and Button backgrounds, plus text in
Label and Button widgets using a loaded TrueType font.

To run a finite display smoke test:

```powershell
.\build\examples\tuneui_demo.exe --frames 3
```

To load another project:

```powershell
.\build\examples\tuneui_demo.exe --project path/to/project.json
```


## Text rendering

The demo also loads a TrueType font and renders `Label` and `Button` text. On
Windows the default font path is `C:/Windows/Fonts/segoeui.ttf`; override it with
`--font <path>` when using another font or platform. The first implementation
bakes printable ASCII into a 512x512 bitmap atlas. UTF-8 shaping, CJK glyph ranges, font fallback and advanced paragraph layout
are not implemented yet. Basic width-based line wrapping and left/center/right
horizontal alignment are supported.

```powershell
.\build\examples\tuneui_demo.exe --font C:\Windows\Fonts\arial.ttf
```


## Pointer interaction

The demo wires runtime click callbacks to both sample buttons. Move the pointer over a
button to see its hover color, hold the left mouse button to see its pressed color,
and release over the same button to trigger a message in the console. Releasing outside
the button cancels the click.

See [`docs/INPUT_AND_INTERACTION.md`](../docs/INPUT_AND_INTERACTION.md) for the
`InputDispatcher` API and current limitations.
