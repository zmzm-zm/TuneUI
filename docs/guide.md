# TuneUI 使用指南

## 1. 基本概念

TuneUI 使用 JSON 文件描述 UI 项目。项目文档包含项目设置、资源、页面以及页面中的节点数据。

运行时大致经过以下流程：

```text
project.json
    ↓
UIDocument
    ↓
文档解析与语义校验
    ↓
WidgetFactory
    ↓
Runtime Widget Tree
    ↓
Renderer
    ↓
窗口
```

JSON 文档是持久化配置来源。Runtime Widget Tree 是根据文档生成的运行时对象树，不应被当作另一份独立配置。

## 2. UI 项目目录

Demo 项目位于：

```text
examples/demo/
├── main.cpp
└── ui/
    ├── project.json
    └── pages/
```

`project.json` 是项目入口文件。页面数据放在 `pages/` 中。项目资源路径应相对于 UI 项目根目录解析。

示例程序默认使用：

```cpp
tuneui::ApplicationConfig config;
config.projectPath = "./ui/project.json";

tuneui::Application app(config);
```

因此运行示例时，工作目录应为 `examples/demo`。不要把开发机上的绝对路径写入项目配置。

## 3. 自动运行模式

最简单的方式是调用 `Application::run()`：

```cpp
#include <tuneui/Application.h>

int main() {
    tuneui::Application app;

    app.setOnClick("start_button", [] {
        // 按钮点击后的逻辑
    });

    return app.run();
}
```

`run()` 会完成初始化并进入主循环。窗口事件轮询、更新、渲染和帧交换由 Application 管理。

## 4. 手动运行模式

需要自行控制循环时，可以使用手动模式：

```cpp
#include <tuneui/Application.h>

int main() {
    tuneui::Application app;

    if (!app.initialize()) {
        return 1;
    }

    while (!app.shouldClose()) {
        app.pollEvents();
        app.update();
        app.render();
    }

    app.shutdown();
    return 0;
}
```

`render()` 内部负责完整帧流程，包括开始帧、清理画面、渲染 Widget Tree、结束帧以及交换缓冲区。应用层不需要手动调用 Renderer 的 beginFrame/endFrame 或窗口的 swapBuffers。

## 5. Application 配置

可以通过 `ApplicationConfig` 配置项目入口、窗口标题、垂直同步和字体像素高度等选项：

```cpp
tuneui::ApplicationConfig config;
config.projectPath = "./ui/project.json";
config.windowTitle = "TuneUI Demo";
config.vsync = true;
config.fontPixelHeight = 24;

tuneui::Application app(config);
```

如果 `windowTitle` 留空，窗口标题使用项目名称。字体资源由项目文档中的默认字体设置和字体资源条目解析；不要依赖操作系统上的固定字体绝对路径。

## 6. 点击事件

可以按控件 ID 设置点击回调：

```cpp
app.setOnClick("start_button", [] {
    // 处理点击
});
```

回调可以在初始化前设置，也可以在初始化后设置。控件 ID 必须与 UI 文档中的节点 ID 对应。

## 7. 注册自定义控件

自定义控件通过 `WidgetDescriptor` 注册。注册应在 `initialize()` 或 `run()` 初始化运行时之前完成：

```cpp
tuneui::Application app;

// 根据 WidgetDescriptor 的定义填充自定义控件描述
// app.registerWidget(descriptor);

if (!app.initialize()) {
    return 1;
}
```

具体属性和创建回调以 `WidgetDescriptor`、`PropertyDescriptor` 及 Widget Registry 的头文件定义为准。

## 8. 路径与资源安全

- 项目入口路径由应用配置提供。
- 项目内部资源路径相对于项目根目录解析。
- 资源解析应阻止路径逃逸到项目目录之外。
- 不要将个人电脑上的绝对路径提交到示例 JSON。
- 资源加载失败时，应提供错误信息；字体加载失败不应导致纯色 UI 无法显示。

## 9. 常见问题

### 找不到 `project.json`

检查程序的当前工作目录。Demo 使用 `./ui/project.json`，因此应从 `examples/demo` 作为工作目录启动。

### 窗口标题不正确

检查 `ApplicationConfig::windowTitle`。留空时会使用项目名称。

### 点击回调没有触发

确认 `setOnClick()` 使用的控件 ID 与页面 JSON 中的节点 ID 完全一致，并确认该节点是可交互控件。

### 字体没有显示

检查项目文档中的默认字体设置、字体资源条目和相对资源路径。字体加载失败时，先确认窗口和基础控件渲染正常。
