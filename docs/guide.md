# TuneUI Guide

本指南合并了架构、JSON 项目格式、控件注册、输入交互和代码约定。它描述当前代码实际支持的行为；尚未实现的内容统一放在仓库根目录的 [`todo.md`](../todo.md)。

## 目录

- [架构说明](#architecture)
- [JSON 项目格式](#json-format)
- [控件注册与创建](#widget-registry)
- [输入与交互](#pointer-input)
- [代码约定](#code-style)

---


<a id="architecture"></a>

## TuneUI 当前架构

本文只描述当前代码中已经存在的模块和数据流。计划中的热更新、编辑器连接与调试协议不会被描述成已实现功能。

## 1. 总体数据流

```text
project.json + pages/*.json
          │
          ▼
      UIDocument ─────── DocumentData / PageData / NodeData ──────┐
          │                                                       │
          └── revision / ChangeSet                                 │
                                                                  ▼
WidgetRegistry ────── WidgetDescriptor / Creator ─────────► WidgetFactory
                                                                  │
                                                                  ▼
                                                              RuntimeTree
                                                                  │
                    ┌─────────────────────────────────────────────┼──────────────┐
                    ▼                                             ▼              ▼
               LayoutEngine                                InputDispatcher  renderWidgetTree
              计算 bounds                                  Button 鼠标交互         │
                                                                            Widget / Font
                                                                                 │
                                                                            Renderer
                                                                                 │
                                                                              OpenGL
```

`WidgetFactory` 同时依赖 UIDocument 的页面数据和 WidgetRegistry 的类型描述符。`FontManager` 由应用管理并向 `renderWidgetTree()` 提供所选字体。`Window` 负责 GLFW 窗口、OpenGL 上下文和输入事件采集；`InputState` 保存每帧输入状态。

## 2. 核心职责

### UIDocument：持久化文档模型

位置：`include/tuneui/document/Document.h`、`src/document/Document.cpp`

- 从项目清单读取 page 文件和资源/组件引用。
- 保存 `DocumentData`，包括项目设置、页面、图层和递归控件节点。
- 执行 JSON 语法、基本结构、ID 唯一性、引用和项目目录路径约束检查。
- 提供 `setProperty`、`setLayout`、`insertNode`、`removeNode` 等修改 API。
- 文档修改会增加 revision，并记录 `ChangeSet`。

UIDocument 是持久化配置的来源。运行时不应反向成为另一份可持久化配置。

### WidgetRegistry / WidgetFactory：从描述到运行时树

位置：`include/tuneui/widgets/`

`WidgetRegistry` 保存允许创建的控件类型、属性描述符、默认值和 creator。`WidgetFactory` 根据选定页面读取 `UIDocument`，创建独立的 `RuntimeTree`。

当前内置类型：`Panel`、`Label`、`Button`。当前 `WidgetFactory::create()` 是整页创建流程，不会根据后续 `ChangeSet` 自动更新已有运行时树。

### Widget / LayoutEngine：运行时 UI 树

位置：`include/tuneui/ui/`

`Widget` 持有父子关系、稳定树路径 ID、布局约束、计算 bounds、可见/启用状态、属性和运行时点击回调。`LayoutEngine` 当前支持 Absolute、Horizontal、Vertical 三种直接子节点布局。

脏标记目前用于失效状态记录；渲染仍会遍历所有可见节点，不是完整的局部重绘系统。

### InputState / InputDispatcher：输入采集和分发

`Window` 通过 GLFW 回调把输入写入 `InputState`。应用每帧调用 `InputDispatcher::update()`，当前只对 `Button` 做鼠标命中、悬停、按下和释放点击判断。

输入回调在 C++ 运行时绑定，不从 JSON 加载可执行代码。

### Renderer / Font：绘制

`Renderer` 提供 OpenGL 2D 绘制能力。`renderWidgetTree()` 计算布局，按 floor、z-index 和树遍历顺序调用 Widget 绘制。基类 `Widget` 当前支持 `background` 系列颜色属性与可选文本绘制。

`Font` 使用 stb_truetype 将 ASCII 32–127 烘焙到位图图集。`FontManager` 按应用自定义 ID 持有字体。字体纹理依赖有效 OpenGL 上下文。

## 3. 当前已实现与未接通的边界

| 项目 | 当前代码状态 |
| --- | --- |
| JSON 项目和 page 加载 | 已实现基础加载和结构验证 |
| 资源路径安全检查 | 已实现相对路径与项目根目录约束；资源内容尚未由资源系统加载 |
| Component 文件引用 | 会解析引用路径并检查文件/JSON；尚未把组件实例展开进运行时树 |
| JSON Schema | Schema 文件存在；C++ Loader 尚未执行 Draft 2020-12 Schema 验证 |
| 文档 ChangeSet | 已记录；没有 RuntimeReconciler 消费它 |
| 页面运行时树 | 可通过 WidgetFactory 整页创建；没有增量同步/热重载 |
| 图层属性 | `zIndex` 用于运行时排序；`clip` 和图层 `layout` 当前没有完整接入渲染/布局 |
| 布局 | 基础绝对/水平/垂直布局；没有 fit/fill、flex、百分比或完整 JSON box model |
| 文本 | ASCII 字体图集、测量和绘制；没有 UTF-8 字形处理和 CJK 排版 |
| 输入 | Button 左键悬停、按下、释放和点击；没有键盘焦点/通用事件系统 |
| Socket 调试器 | 尚未实现 |

## 4. 设计约束

1. JSON 是持久化 UI 配置的唯一来源；运行时 Widget Tree 是派生数据。
2. Widget 的裸指针只在对应 RuntimeTree 生命周期内有效。销毁或重建运行时树后，应用必须重新查找并绑定回调。
3. GL 资源必须在有效上下文存在时创建和销毁。`Renderer`、`FontManager` 等 GL 资源对象应先于 `Window` 析构。
4. JSON 不保存 C++ 函数、脚本片段或任意可执行内容。
5. 运行时树更新、热重载和调试器协议应通过文档模型边界设计，不应让调试器直接操作 Renderer 或散落的 Widget 指针。

## 5. 计划中的目标流水线

未来文档修改同步目标：

```text
JSON Files
   ↓
Document Loader / Validator / Reference Resolver
   ↓
UIDocument
   ↓
ChangeSet
   ↓
RuntimeReconciler
   ↓
Runtime Widget Tree
   ↓
LayoutEngine / InputDispatcher / Renderer
```

`RuntimeReconciler`、文件变更监听、最后有效状态保留和 Socket Debugger 都是后续工作，尚不能依赖。


---


<a id="json-format"></a>

## JSON 项目格式（version 1）

TuneUI 使用混合文件结构：项目清单集中描述页面和资源；每个页面独立保存。当前格式已经能被 `UIDocument` 读取，但其中一部分字段目前只保存为文档数据，尚未接入运行时行为。

## 1. 目录结构

```text
MyApplication/
├── project.json
├── pages/
│   ├── main.json
│   └── settings.json
├── components/
├── assets/
└── fonts/

TuneUI 仓库中的演示项目实际位于 `examples/demo/ui/`；公共 JSON Schema 位于仓库根目录的 `schemas/`。
```

## 2. 项目清单 `project.json`

```json
{
  "format": "tuneui",
  "version": 1,
  "name": "MyApplication",
  "designSize": [1280, 720],
  "settings": {
    "scaleMode": "fit"
  },
  "resources": {},
  "components": [],
  "pages": [
    { "id": "main", "source": "pages/main.json" }
  ],
  "startupPage": "main"
}
```

字段说明：

| 字段 | 当前行为 |
| --- | --- |
| `format` | 必须是 `tuneui` |
| `version` | 当前仅接受 `1` |
| `name` | 项目名称；缺省时从项目目录名推导 |
| `designSize` | 必须是两个正数，作为设计画布宽高 |
| `settings` | 必须是对象；`defaultFont` 会检查是否引用已声明资源，其他设置暂不驱动运行时 |
| `resources` | 对象；每项要求 `type` 和 `path`，检查 ID、文件存在性和路径边界 |
| `components` | 引用数组；当前检查引用路径、文件存在和 JSON 语法，不会实例化组件 |
| `pages` | 必须声明至少一个页面；每项含 `id` 和 `source`，加载相应页面文件 |
| `startupPage` | 若非空，必须引用已声明页面；由示例选择启动页 |

资源和文档引用路径相对于 `project.json` 所在目录。当前拒绝绝对路径和逃逸项目根目录的路径。

## 3. 页面文件

```json
{
  "id": "main",
  "background": [0.055, 0.065, 0.085, 1.0],
  "layers": [
    {
      "id": "content",
      "zIndex": 0,
      "clip": false,
      "layout": { "mode": "absolute" },
      "children": [
        {
          "id": "title",
          "type": "Label",
          "layout": {
            "mode": "absolute",
            "position": [24, 20],
            "size": [300, 48]
          },
          "properties": {
            "text": "TuneUI",
            "fontSize": 28,
            "color": [1, 1, 1, 1]
          },
          "events": {},
          "children": []
        }
      ]
    }
  ]
}
```

当前加载器读取 `id`、`background` 和 `layers`。图层中的 `id`、`zIndex`、`clip`、`layout`、`children` 会被解析为 `PageData`/`LayerData`。在当前 `WidgetFactory` 中，图层 `zIndex` 会用于运行时排序；`clip` 和图层 `layout` 尚未完整接入运行时布局/裁剪。

## 4. 控件节点

控件节点结构：

```json
{
  "id": "primary-button",
  "type": "Button",
  "layout": {
    "mode": "absolute",
    "position": [24, 80],
    "size": [180, 40]
  },
  "properties": {
    "text": "Continue",
    "enabled": true,
    "background": [0.22, 0.43, 0.78, 1.0],
    "hoverBackground": [0.28, 0.52, 0.9, 1.0],
    "pressedBackground": [0.16, 0.31, 0.56, 1.0],
    "disabledBackground": [0.2, 0.21, 0.24, 1.0],
    "fontSize": 16,
    "textColor": [1, 1, 1, 1]
  },
  "events": {},
  "children": []
}
```

必需字段：非空字符串 `id` 和 `type`。可选对象：`layout`、`properties`、`events`、`extensions`；可选数组 `children`。节点 ID 在一个项目范围内不可重复。

`events` 当前只作为 JSON 数据读取/保存，不会创建 C++ 回调。事件回调需要由应用在 RuntimeTree 创建后绑定。

## 5. 当前支持的布局字段

控件节点的 `layout` 当前支持：

| 字段 | 类型 | 当前解释 |
| --- | --- | --- |
| `mode` | 字符串 | `absolute`、`horizontal`、`vertical` |
| `position` | `[x, y]` 数字数组 | 绝对布局请求位置；缺省为 `[0, 0]` |
| `size` | `[width, height]` 数字数组 | 请求宽高；缺省为 `[0, 0]` |
| `spacing` | 数字 | Horizontal / Vertical 容器的子项间距 |

所有坐标和尺寸均为逻辑像素。当前 JSON 工厂没有解析 fit/fill 字符串、margin、padding、border、百分比或 flex 约束；虽然运行时 `LayoutStyle::BoxModel` 已有部分数据结构，但这些字段尚未通过 JSON 接入。

## 6. 内置控件和属性

实际允许的属性由 `WidgetRegistry` 描述符决定。当前内置属性如下：

| 控件 | 当前属性 | 用途 |
| --- | --- | --- |
| `Panel` | `background` | 背景颜色 `[r,g,b,a]` |
| `Label` | `text`、`fontSize`、`color`、`textAlign` | ASCII 文本、字号、颜色、水平对齐 `left/center/right` |
| `Button` | `text`、`enabled`、`background`、`hoverBackground`、`pressedBackground`、`disabledBackground`、`fontSize`、`textColor` | 按钮文本、启用状态、四种背景状态及文本样式 |

颜色数组为四个数值分量，范围建议使用 `[0,1]`。实际转换按属性描述符检查 JSON 类型。

## 7. 验证范围与 Schema

`schemas/` 提供 JSON Schema 文件，供编辑器或外部工具使用。但当前 C++ `UIDocument` 并没有调用 Draft 2020-12 Schema 验证器。

C++ 加载器当前执行的检查包括：JSON 语法和对象结构、必需字段、页面和资源引用、项目根目录路径约束、重复 ID、启动页引用以及默认字体资源 ID 引用。控件属性类型和未知属性由 `WidgetFactory` 根据注册描述符检查，而不是由 `UIDocument` 在 load 阶段检查。

## 8. 仍未实现的格式能力

- Component 文件展开、参数替换和复用实例化。
- JSON `events` 到声明式事件绑定（目前只能在 C++ 中绑定运行时回调）。
- 完整 box model / fit / fill / flex / 百分比布局。
- 图层 `clip` 对渲染裁剪和命中测试的完整影响。
- 文档变更到 RuntimeTree 的增量同步。
- C++ 运行时 Schema 验证。

这些能力应先在 [../todo.md](../todo.md) 中完成设计和验收定义，再扩展格式；不要提前把尚未支持的字段写入项目并假设其会生效。


---


<a id="widget-registry"></a>

## 控件注册与运行时创建

`WidgetRegistry` 定义 JSON 中允许使用的控件类型。`WidgetFactory` 根据 `UIDocument` 的页面数据创建独立的运行时 `Widget` 树。

## 1. 创建内置控件

```cpp
#include <tuneui/document/Document.h>
#include <tuneui/widgets/WidgetFactory.h>

using namespace tuneui;

UIDocument document;
if (!document.load("examples/demo/ui/project.json")) {
    // 检查 document.errors()
}

WidgetRegistry registry;
registerBuiltinWidgets(registry); // Panel、Label、Button

WidgetFactory factory(registry);
RuntimeTree runtime = factory.create(document, "main");
if (!runtime.valid()) {
    for (const auto& error : runtime.errors()) {
        std::cerr << error << '\n';
    }
}
```

`RuntimeTree` 持有 `root` 和从节点 ID 到 `Widget*` 的索引。索引中的指针仅在该 RuntimeTree 生命周期内有效。

## 2. 内置控件

| 类型 | 当前绘制行为 | 注册属性 |
| --- | --- | --- |
| `Panel` | 绘制 `background` 矩形 | `background` |
| `Label` | 有字体时绘制 `text` | `text`、`fontSize`、`color`、`textAlign` |
| `Button` | 绘制状态背景和文本；由 `InputDispatcher` 接受鼠标输入 | `text`、`enabled`、`background`、`hoverBackground`、`pressedBackground`、`disabledBackground`、`fontSize`、`textColor` |

所有内置类型当前由基础 `Widget` 实例承载，而不是独立的 Panel/Label/Button C++ 子类。绘制行为由基类的属性处理完成。

## 3. 自定义控件注册

```cpp
class Gauge final : public tuneui::Widget {
public:
    explicit Gauge(const std::string& key)
        : Widget("Gauge", key) {}

    void render(tuneui::Renderer& renderer) override {
        Widget::render(renderer); // 保留 background 默认绘制
        // 追加 Gauge 自己的绘制内容
    }
};

tuneui::WidgetDescriptor descriptor;
descriptor.type = "Gauge";
descriptor.properties.push_back({
    "value",
    tuneui::DescriptorValueType::Number,
    0.0,
    true,   // hasDefault
    true,   // serializable
    false,  // affectsLayout
    true    // affectsPaint
});
descriptor.creator = [](const std::string& key) {
    return std::make_unique<Gauge>(key);
};

if (!registry.registerWidget(std::move(descriptor))) {
    // 类型名为空、creator 为空、属性名重复或类型已注册
}
```

属性描述符中的 `defaultValue` 必须与 `type` 对应的 `PropertyValue` 类型一致。`registerWidget()` 会检查空类型名、creator、空/重复属性名和重复类型名。

## 4. 工厂错误

工厂会报告：

- 未注册的 widget type；
- 描述符中不存在的属性；
- JSON 值与属性描述符类型不匹配；
- 页面未找到或文档尚未加载；
- 构建运行时树时发生的节点错误。

出现错误时，`RuntimeTree::valid()` 为 false，根节点不会作为有效运行时树返回。工厂不会修改来源 `UIDocument`。

## 5. 文档和运行时树的边界

```text
UIDocument (配置数据) ──WidgetFactory──> RuntimeTree (运行时对象)
```

修改 `UIDocument` 会生成 revision 和 `ChangeSet`，但当前没有 `RuntimeReconciler` 自动把变化应用到已存在的 RuntimeTree。需要反映文档变化时，现阶段需重新创建运行时树，并重新绑定 C++ 点击回调。

运行时回调不写入 JSON。JSON 不能携带任意 C++ 函数或可执行指令。

## 6. 当前限制

- 内置控件还没有独立 C++ 类层次；扩展控件可继承 `Widget`。
- 没有组件文件实例化与参数替换。
- 没有文档变更的增量合并和热更新。
- 自定义 Widget 的绘制需自行遵守 OpenGL 上下文生命周期。

JSON 属性完整列表见 [JSON 格式](guide.md#json-format)，公开接口见 [API 参考](api.md)。


---


<a id="pointer-input"></a>

## 输入与交互

TuneUI 将平台输入采集与控件交互分开：

```text
GLFW callbacks → Window::input() / InputState → InputDispatcher → Widget 状态与点击回调
```

## 1. 每帧调用顺序

```cpp
tuneui::InputDispatcher dispatcher;

while (!window.shouldClose()) {
    window.pollEvents();

    dispatcher.update(*runtime.root, window.input());

    // beginFrame / renderWidgetTree / endFrame ...

    window.input().endFrame();
}
```

`InputState` 保存当前帧输入。`endFrame()` 用于清除按键边沿、鼠标边沿、滚轮、鼠标 delta 和文本输入等一次性数据，应在应用消费完本帧输入后调用一次。

## 2. 当前支持的指针交互

目前 `InputDispatcher` 只将 `Button` 视为可交互目标，使用逻辑像素 bounds 做矩形命中测试。多个控件重叠时，按 floor 和 z-index 排序，靠后的绘制层优先命中。

点击条件：

1. 鼠标左键在按钮上按下；
2. 鼠标左键在同一个按钮上释放；
3. 按钮在释放时仍然启用。

按下后拖出按钮再释放不会触发点击。窗口失焦会清除悬停和按下捕获状态。

## 3. 运行时绑定回调

```cpp
if (auto* button = runtime.root->findById("main/primary-button")) {
    button->setOnClick([] {
        // 执行应用自己的动作
    });
}
```

`setOnClick()` 可在 Widget 上设置，但 `InputDispatcher` 当前只会激活启用的 `Button`。回调是运行时数据，不属于 JSON；重建 RuntimeTree 后必须重新绑定。

## 4. Button 状态

`Widget` 提供 `isHovered()`、`isPressed()` 和 `isEnabled()`。绘制背景时按下列优先级寻找属性：

1. 禁用：`disabledBackground`
2. 按下：`pressedBackground`
3. 悬停：`hoverBackground`
4. 默认：`background`

未设置状态专属颜色时回退到 `background`。JSON 的 `enabled` 属性初始化 Button 的启用状态；运行时也可调用 `setEnabled(false)`。

## 5. 当前不支持

- 键盘焦点、Tab 导航和键盘激活；
- 通用指针事件、事件捕获/冒泡和滚轮控件分发；
- 输入框和文本编辑控件；
- 可访问性语义；
- 命中测试对 JSON 图层 clip / Renderer scissor 的完整约束。

`InputState` 已经收集键盘、字符和滚轮信息，但这些输入目前尚未连接到通用控件事件系统。不要把“平台层能读取输入”误认为“控件层已经支持该交互”。


---


<a id="code-style"></a>

## TuneUI 代码风格

本文件是命名与代码风格的唯一约定。项目构建见 [README](../README.md)，架构见 [guide.md#architecture](guide.md#architecture)，公开接口见 [api.md](api.md)。

## 1. 命名

| 种类 | 规则 | 正例 |
| --- | --- | --- |
| 类、结构体、枚举 | PascalCase | `Window`、`QuadCommand`、`TextureFilter` |
| 函数、普通变量 | camelCase | `parseCondition`、`nextLabel` |
| 成员变量 | camelCase + 尾随 `_` | `window_`、`mouseX_`、`level_` |
| 常量 | PascalCase | `MouseButtonCount`、`MaxVerticesPerBatch` |
| 枚举值 | PascalCase | `MouseButton::Left`、`TextureFilter::Nearest` |
| 宏 | SCREAMING_SNAKE_CASE | `CHECK` |
| 类型别名 | PascalCase | `Vec2`、`Color`、`ModifierMask` |
| 命名空间 | 全小写 | `tuneui` |

不引入 `k` 常量前缀，也不引入 `s_` / `g_` 文件级变量前缀。匿名命名空间已足以限制实现文件内部符号。

## 2. 排版

- 4 空格缩进，不使用 Tab；行宽尽量控制在 100 列。
- 花括号与控制语句同行（K&R）。
- 指针和引用符号贴类型：`const Rect& rect`、`char* p`。
- 头文件使用 `#pragma once`。
- include 分组并用空行区分：项目头文件、第三方头文件、标准库头文件；涉及 GL 的实现文件遵守现有 glad 包含顺序。
- 优先使用 `const` / `constexpr`；类型转换使用 `static_cast`；不使用 `using namespace`。

## 3. 注释与文档

- 代码注释使用英文，解释原因、生命周期或约束，不逐行复述代码。
- 公共头文件中的类和非平凡接口应有简短英文注释，说明职责和必要前置条件。
- 项目文档使用中文；API 名称、类型和代码示例保留原始拼写。
- 文档必须反映当前代码。计划功能写入根目录 `../todo.md`，不得在 API 或 JSON 格式文档中写成已实现。
- 新增/修改公开接口时同步更新 `docs/api.md` 和相关模块指南。
- 改变用户可见行为时更新相关文档与测试；当前状态统一维护在根目录 `../todo.md`。

## 4. 修改自查

- [ ] 命名符合约定，没有引入类型前缀或全局变量前缀。
- [ ] 公共头文件说明了生命周期、线程或上下文要求。
- [ ] 行为变化有对应测试，或说明无法自动测试的原因。
- [ ] JSON 示例中的字段确实由当前加载器/工厂/运行时消费。
- [ ] API、模块说明和 TODO 的实现状态一致。


---
