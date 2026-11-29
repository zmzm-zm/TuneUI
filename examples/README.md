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
`renderWidgetTree` and the OpenGL renderer. The sample currently demonstrates
solid-color Panel and Button rectangles. Label text, font rendering, and button
interaction are not implemented by this rendering stage yet.

To run a finite display smoke test:

```powershell
.\build\examples\tuneui_demo.exe --frames 3
```

To load another project:

```powershell
.\build\examples\tuneui_demo.exe --project path/to/project.json
```
