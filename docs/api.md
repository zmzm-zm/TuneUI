# TuneUI API 参考

本文档概述当前 Application 层公开接口。具体类型、默认值和签名应以 `include/tuneui/` 中的头文件为准。

## ApplicationConfig

用于配置 Application 初始化行为。

| 成员 | 用途 |
|---|---|
| `projectPath` | UI 项目入口 JSON 路径，默认使用 `./ui/project.json` |
| `windowTitle` | 窗口标题；为空时使用项目名称 |
| `vsync` | 是否启用垂直同步 |
| `fontPixelHeight` | 字体图集使用的目标像素高度 |
| `maxFrames` | 帧数限制，主要用于示例或自动化 smoke test；负值表示不限制 |

示例：

```cpp
tuneui::ApplicationConfig config;
config.projectPath = "./ui/project.json";
config.windowTitle = "TuneUI";
config.vsync = true;
config.fontPixelHeight = 24;
```

## Application

Application 是应用层入口，负责协调文档、控件注册表、控件工厂、运行时控件树、窗口、渲染器、字体管理器和输入分发器。

### 构造与配置

```cpp
Application();
explicit Application(ApplicationConfig config);

void setConfig(ApplicationConfig config);
const ApplicationConfig& config() const;
```

创建 Application 时可以使用默认配置，也可以传入自定义配置。初始化前可以通过 `setConfig()` 修改配置。

### 控件与事件

```cpp
void setOnClick(const std::string& widgetId,
                std::function<void()> handler);

bool registerWidget(WidgetDescriptor descriptor);
```

- `setOnClick()` 为指定控件 ID 设置点击回调。
- `registerWidget()` 注册自定义控件描述，应在初始化之前调用。
- 控件 ID 应与 UI 文档中的节点 ID 一致。

### 自动运行模式

```cpp
int run();
```

`run()` 执行初始化并进入主循环，结束后负责清理运行时资源。适合一般应用程序。

### 手动运行模式

```cpp
bool initialize();
void pollEvents();
void update();
void render();
bool shouldClose() const;
void requestClose();
void shutdown();
```

| 接口 | 作用 |
|---|---|
| `initialize()` | 加载并校验项目，创建运行时对象和窗口 |
| `pollEvents()` | 轮询窗口输入与事件 |
| `update()` | 执行每帧更新 |
| `render()` | 完成一整帧渲染并交换缓冲区 |
| `shouldClose()` | 查询应用是否应退出 |
| `requestClose()` | 请求关闭应用 |
| `shutdown()` | 释放运行时资源 |

手动模式的典型调用顺序：

```cpp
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
```

应用层不需要自行管理 Renderer 的帧开始/结束，也不需要直接交换窗口缓冲区。

### 状态与错误

```cpp
bool isInitialized() const;
const std::string& lastError() const;
```

- `isInitialized()` 返回当前是否已完成初始化。
- `lastError()` 提供最近一次初始化或运行错误的文本信息。

## 文档模型

`UIDocument` 负责加载、验证和修改 UI 项目文档。文档数据包含项目设置、页面、图层、节点和资源引用等信息。

文档修改通过其 API 执行，并由 revision 与 `ChangeSet` 记录变更。Runtime Widget Tree 是文档生成的运行时结果；运行时同步机制由后续 Runtime Reconciler 负责。

## 控件注册

控件注册相关类型包括：

- `WidgetDescriptor`：描述控件类型及创建方式。
- `PropertyDescriptor`：描述控件属性及其校验规则。
- `WidgetRegistry`：保存控件类型注册信息。
- `WidgetFactory`：根据描述创建控件实例。

内置控件包括 Panel、Label 和 Button。扩展控件时，应优先使用注册机制，而不是修改核心工厂的类型分支。

## 渲染、字体与输入

- `Renderer`：负责 OpenGL 渲染。
- `FontManager`：负责字体加载和字形图集管理。
- `InputDispatcher`：负责指针输入分发及悬停、按下、释放等交互状态。
- `Window`：封装窗口与底层窗口事件。

Application 对这些模块进行统一协调。一般应用代码应优先使用 Application 提供的接口，而不是直接操作底层模块。

## 兼容性说明

本页是 Application 层的概览，不替代头文件中的完整声明。若文档与当前源码不一致，以源码为准；新增公开接口时，应同步更新本页。
