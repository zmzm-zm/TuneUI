# TuneUI 示例程序

本示例使用高级入口 `tuneui::Application`。UI 项目路径在 `examples/demo/main.cpp` 中设置为 `./ui/project.json`，相对于程序运行时的当前工作目录。

在仓库根目录构建：

```powershell
cmake -S . -B build -G Ninja -DTUNEUI_BUILD_EXAMPLES=ON -DTUNEUI_BUILD_TESTS=ON
cmake --build build
```

从示例目录运行，确保相对路径正确：

```powershell
cd examples/demo
..\..\build\examples\tuneui_demo.exe
```

运行一个有限帧数的显示环境冒烟测试：

```powershell
..\..\build\examples\tuneui_demo.exe --frames 3
```

示例通过 `tuneui::Logger` 输出按钮点击日志。程序默认只写入控制台；需要写入文件时，在初始化阶段配置 `LoggerConfig::file` 和 `LoggerConfig::filePath`。日志接口和配置项见 [`docs/API.md`](../../docs/API.md) 的日志系统章节。

示例不会通过命令行参数传入项目或字体路径。需要切换项目时，修改 `main.cpp` 中的 `ApplicationConfig::projectPath`。字体作为项目资源声明，并通过 `settings.defaultFont` 选择，不依赖固定的操作系统字体路径。
