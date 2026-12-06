# TuneUI Demo

The demo uses the high-level `tuneui::Application` API. Its UI project is configured in
`examples/demo/main.cpp` as `./ui/project.json`, relative to the demo working directory.

Build from the repository root:

```powershell
cmake -S . -B build -G Ninja -DTUNEUI_BUILD_EXAMPLES=ON -DTUNEUI_BUILD_TESTS=ON
cmake --build build
```

Run from the demo directory so the relative project path resolves consistently:

```powershell
cd examples/demo
..\..\build\examples\tuneui_demo.exe
```

For a display-enabled smoke run:

```powershell
..\..\build\examples\tuneui_demo.exe --frames 3
```

The example intentionally does not pass project or font paths on the command line. Edit
`ApplicationConfig::projectPath` in `main.cpp` to select another project. Fonts are declared
as project resources and selected through `settings.defaultFont`; no operating-system font
path is assumed.
