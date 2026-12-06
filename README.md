# TuneUI

TuneUI 是一个基于 **C++23、GLFW 和 OpenGL 3.3 Core** 的保留模式 UI 库。UI 项目的持久化配置由 JSON 文档保存，C++ 运行时通过控件工厂创建 RuntimeTree，再由布局、输入和渲染模块处理。

> 项目仍处于开发阶段，公开 API 可能调整。当前包含 JSON 文档模型、控件注册与创建、基础布局和矩形绘制、ASCII 字体文本绘制、Button 鼠标交互、统一日志系统，以及首版运行时增量同步。完整布局、键盘焦点和独立调试器仍未实现。

## 当前能力

| 模块 | 已有能力 | 当前限制 |
| --- | --- | --- |
| 文档 | 项目清单和页面 JSON 加载、校验、保存、属性/布局/节点修改、revision/ChangeSet | 尚未接入 JSON Schema 验证；组件实例化未完成 |
| Widget | Panel、Label、Button，Registry、Factory、属性系统 | 自定义控件需通过 C++ 注册和实现 |
| 运行时同步 | 属性、布局更新；节点子树插入、删除、移动和类型替换；Layer 插入、删除、重排与属性更新；尽量保留 Widget 实例 | `Layer.clip` 目前只保存为运行时属性，实际裁剪尚未实现 |
| 布局 | Absolute、Horizontal、Vertical | fit/fill、flex、百分比和完整 BoxModel 解析未完成 |
| 渲染 | OpenGL 矩形、纹理、TrueType 字体图集 | 字体目前仅支持 ASCII 32–127 |
| 输入 | 鼠标悬停、按下、释放、点击回调和禁用状态 | 键盘焦点、Tab 导航、事件冒泡和输入框未实现 |
| 日志 | 控制台日志、级别过滤、滚动文件日志 | 默认只输出控制台；文件日志需主动启用 |

架构与详细 C++ 接口见 [`docs/API.md`](docs/API.md)；JSON 文件格式见 [`docs/JSON_FORMAT.md`](docs/JSON_FORMAT.md)，输入交互说明见 [`docs/INPUT_AND_INTERACTION.md`](docs/INPUT_AND_INTERACTION.md)，代码约定见 [`docs/STYLE.md`](docs/STYLE.md)。

## 构建

当前 CMake 配置面向 **Windows + MinGW-w64 GCC**，使用 Ninja；MSVC 会在配置阶段被拒绝。编译器和标准库需要支持 C++23，包括 `<format>` 和 `<print>`。

```powershell
cmake -S . -B build -G Ninja `
  -DTUNEUI_BUILD_EXAMPLES=ON `
  -DTUNEUI_BUILD_TESTS=ON

cmake --build build
ctest --test-dir build --output-on-failure
```

首次配置时，CMake FetchContent 会获取并构建 GLFW、spdlog；启用测试时还会获取 GoogleTest。首次配置需要网络，后续会复用构建目录中的下载缓存。

## 第三方依赖

| 依赖 | 管理方式 | 用途 |
| --- | --- | --- |
| GLFW 3.5.1 | FetchContent | 窗口、输入和 OpenGL 上下文 |
| spdlog 1.17.0 | FetchContent | 日志后端；TuneUI 用自己的 `Logger` 封装公开接口 |
| GoogleTest 1.15.2 | FetchContent（启用测试时） | 单元测试 |
| GLAD | 本地 `third_party/` | OpenGL 函数加载 |
| GLM | 本地 `third_party/` | 数学类型与矩阵运算 |
| KHR | 本地 `third_party/` | GLAD 所需的 Khronos 头文件 |
| stb_image / stb_truetype | 本地 `third_party/` | 图像解码与字体栅格化 |
| nlohmann/json | 本地 `third_party/` | JSON 解析与序列化 |

GLAD、GLM、KHR、stb 和 nlohmann/json 的本地文件需要保留在 `third_party/`。源码包不会覆盖或重新打包该目录。具体结构见 [`third_party/README.md`](third_party/README.md)。

## 日志系统

TuneUI 对外提供统一的 `tuneui::Logger`，普通应用不需要直接依赖 spdlog API：

```cpp
#include <tuneui/log/Logger.h>

int main() {
    tuneui::LoggerConfig config;
    config.level = tuneui::LogLevel::debug;
    config.file = true;
    config.filePath = "logs/tuneui.log";
    if (!tuneui::Logger::initialize(config)) {
        tuneui::Logger::warn("Logger initialization failed; using the fallback logger");
    }

    tuneui::Logger::info("Application started");
    tuneui::Logger::debug("Loaded page: {}", "main");
}
```

默认第一次写日志时自动创建控制台日志器，默认级别为 `info`，不会默认生成日志文件。需要文件日志时，通过 `LoggerConfig::file` 显式开启；文件按大小轮转，默认单文件上限为 5 MiB，最多保留 3 个轮转备份文件（另有当前日志文件）。完整接口见 [`docs/API.md`](docs/API.md) 的 Logger 章节。

## 运行 Demo

仓库维护一个端到端示例。示例自己的项目清单和页面 JSON 放在 `examples/demo/ui/`。

```powershell
.\build\examples\tuneui_demo.exe
```

其他参数：

```powershell
.\build\examples\tuneui_demo.exe --help
.\build\examples\tuneui_demo.exe --frames 3
```

Demo 会加载 JSON 页面、创建 RuntimeTree、加载字体、绘制控件并响应按钮鼠标交互。默认需要可用的桌面显示环境。`--frames` 只限制循环帧数，不代表无头 OpenGL 测试。

## 项目结构

```text
TuneUI/
├── include/tuneui/       # 公共头文件（含 runtime/RuntimeReconciler.h）
├── src/                  # 平台、渲染、UI、文档、runtime、控件和日志实现
├── examples/
│   └── demo/
│       ├── main.cpp
│       └── ui/            # Demo 专属 JSON 项目与页面
├── schemas/              # UI JSON Schema
├── tests/                # 单元测试
├── docs/
│   ├── API.md
│   ├── JSON_FORMAT.md
│   ├── INPUT_AND_INTERACTION.md
│   ├── STYLE.md
│   └── WIDGET_REGISTRY.md
├── third_party/          # 本地 GLAD、GLM、KHR、stb 和 nlohmann/json 文件
└── README.md
```

## 运行时文档编辑

运行期间可以通过 `Application` API 修改节点属性、布局、节点类型与父子关系，也可以插入、删除、排序和更新 Layer。`RuntimeReconciler` 会在安全同步点把文档结构反映到当前活动页面：普通属性/布局更新、节点移动和 Layer 重排尽量复用原 Widget；节点类型变化会创建新 Widget，并迁移点击回调、非序列化属性和子节点。JSON 文件热重载用于外部编辑器保存文件后的整页项目更新；C++ API 则用于程序内的增量编辑。

注意：Layer 的 `clip` 当前会保存并同步为运行时属性，但渲染裁剪尚未实现。
