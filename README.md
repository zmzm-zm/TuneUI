# TuneUI

TuneUI 是一个基于 **C++20、GLFW 和 OpenGL 3.3 Core** 的保留模式 UI 库。持久化 UI 配置由 JSON 文档保存，C++ 运行时通过控件工厂创建 RuntimeTree，再由布局、输入和渲染模块处理。

> 项目仍处于开发阶段，公开 API 可能调整。当前包含 JSON 文档模型、控件注册与创建、基础布局和矩形绘制、ASCII 字体文本绘制，以及 Button 鼠标交互。运行时增量同步、完整布局、键盘焦点和独立调试器仍未实现。

## 当前能力

| 模块 | 已有能力 | 当前限制 |
| --- | --- | --- |
| 文档 | 项目清单和页面 JSON 加载、校验、保存、基础修改 API、revision/ChangeSet | 尚未接入 JSON Schema 验证；组件实例化未完成 |
| Widget | Panel、Label、Button，Registry、Factory、属性系统 | 自定义控件需通过 C++ 注册和实现 |
| 布局 | Absolute、Horizontal、Vertical | fit/fill、flex、百分比和完整 BoxModel 解析未完成 |
| 渲染 | OpenGL 矩形、纹理、TrueType 字体图集 | 字体目前仅支持 ASCII 32–127 |
| 输入 | 鼠标悬停、按下、释放、点击回调和禁用状态 | 键盘焦点、Tab 导航、事件冒泡和输入框未实现 |

后续计划以 [`todo.md`](todo.md) 为准；架构、JSON 格式、控件、交互和代码约定集中在 [`docs/guide.md`](docs/guide.md)，详细 C++ 接口见 [`docs/api.md`](docs/api.md)。

## 构建

当前 CMake 配置面向 **Windows + MinGW-w64 GCC**，使用 Ninja；MSVC 会在配置阶段被拒绝。

```powershell
cmake -S . -B build -G Ninja `
  -DTUNEUI_BUILD_EXAMPLES=ON `
  -DTUNEUI_BUILD_TESTS=ON

cmake --build build
ctest --test-dir build --output-on-failure
```

GLFW 通过 CMake FetchContent 获取，GoogleTest 在启用测试时获取。GLAD、GLM、stb 和 nlohmann/json 的本地文件需要保留在 `third_party/`，预期目录如下：

```text
third_party/
├── include/
│   ├── glad/
│   ├── glm/
│   ├── KHR/
│   ├── nlohmann/
│   └── stb/
└── src/
    ├── glad.c
    ├── stb_image.c
    └── stb_truetype.c
```

本项目源码包不会覆盖你的 `third_party/` 依赖目录。

## 运行 Demo

仓库只维护一个端到端示例。示例自己的项目清单和页面 JSON 放在 `examples/demo/ui/`，不会放在仓库根目录。

```powershell
.\build\examples\tuneui_demo.exe
```

其他参数：

```powershell
.\build\examples\tuneui_demo.exe --help
.\build\examples\tuneui_demo.exe --project examples/demo/ui/project.json
.\build\examples\tuneui_demo.exe --font C:\Windows\Fonts\arial.ttf
.\build\examples\tuneui_demo.exe --frames 3
```

Demo 会加载 JSON 页面、创建 RuntimeTree、加载字体、绘制控件并响应按钮鼠标交互。默认需要可用的桌面显示环境。`--frames` 只限制循环帧数，不代表无头 OpenGL 测试。

## 项目结构

```text
TuneUI/
├── include/tuneui/       # 公共头文件
├── src/                  # 平台、渲染、UI、文档和控件实现
├── examples/
│   └── demo/
│       ├── main.cpp
│       └── ui/            # Demo 专属 JSON 项目与页面
├── schemas/              # UI JSON Schema，供编辑器和外部工具使用
├── tests/                # 单元测试
├── docs/
│   ├── guide.md           # 架构、JSON、控件、交互和代码约定
│   └── api.md             # C++ API 索引及详细说明
├── third_party/          # 本地第三方依赖
├── readme.md
└── todo.md
```
