# TuneUI

TuneUI 是一个基于 C++20 和 OpenGL 3.3 Core 的轻量级 UI 库，使用 JSON 描述 UI 项目，并在运行时构建 Widget Tree。

## 当前技术栈

- C++20
- CMake
- OpenGL 3.3 Core
- GLFW
- GLAD
- GLM
- stb_truetype（字体栅格化）
- nlohmann/json（JSON 解析）

项目以静态库方式构建。

## 项目结构

```text
TuneUI/
├── CMakeLists.txt
├── readme.md
├── todo.md
├── include/
│   └── tuneui/
├── src/
├── examples/
│   └── demo/
│       ├── main.cpp
│       └── ui/
│           ├── project.json
│           └── pages/
├── schemas/
├── docs/
│   ├── guide.md
│   └── api.md
├── tests/
└── third_party/
```

## 构建

需要安装支持 C++20 的 MinGW-w64 GCC、CMake 和 Ninja（或其他受支持的 CMake 生成器）。

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

运行测试（项目启用了测试时）：

```bash
ctest --test-dir build --output-on-failure
```

构建并运行示例：

```bash
cmake -S . -B build -DTUNEUI_BUILD_EXAMPLES=ON
cmake --build build
```

示例程序从其工作目录读取 `./ui/project.json`。运行示例时，应将工作目录设为 `examples/demo`。

## 快速开始

```cpp
#include <tuneui/Application.h>

int main() {
    tuneui::Application app;

    app.setOnClick("start_button", [] {
        // 处理按钮点击
    });

    return app.run();
}
```

`Application` 会负责初始化文档、窗口、渲染器、字体资源和输入分发，并执行主循环。

## 文档

- [使用指南](docs/guide.md)
- [API 参考](docs/api.md)
- [开发计划](todo.md)

## 设计原则

- JSON 是 UI 项目的持久化配置来源。
- Runtime Widget Tree 是 JSON 文档构建出的运行时结果，不作为第二份配置数据。
- 项目资源路径相对于 UI 项目根目录解析，并限制在项目目录范围内。
- 热重载或文档更新失败时，应保留最后一次有效的运行状态。
- 自定义控件通过 Widget Registry 注册，不要求修改核心工厂逻辑。
