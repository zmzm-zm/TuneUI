# 单元测试

TuneUI 的单元测试使用 GoogleTest，并由 CTest 发现和执行。测试尽量覆盖不依赖真实窗口或 OpenGL 上下文的逻辑；窗口创建、着色器、真实 GPU 渲染等行为仍需要单独的集成测试或手工验收。

## 当前测试范围

| 测试文件 | 覆盖内容 |
|---|---|
| `unit_tests.cpp` | 输入状态、矩形数学、文档读写与变更、WidgetRegistry、WidgetFactory |
| `property_tests.cpp` | 属性变体类型和属性元数据 |
| `layout_tests.cpp` | 绝对布局、水平布局、垂直布局、布局失效传播 |
| `widget_tree_tests.cpp` | 节点路径、子节点挂载/分离、属性更新、点击回调 |
| `input_dispatcher_tests.cpp` | Z 顺序命中测试、隐藏父节点、焦点丢失时的状态清理 |
| `runtime_reconciler_tests.cpp` | 属性/布局增量同步、节点插入删除移动、类型替换、Layer 同步、失败重试和 Widget 身份保留 |
| `json_file_watcher_tests.cpp` | JSON 文件修改、创建、删除、目录变化与防抖 |

每个测试应只验证一个明确行为，并尽量避免依赖真实显示器、GPU、当前用户目录或固定临时文件名。

## 构建和运行

在项目根目录配置测试：

```bash
cmake -S . -B cmake-build-debug -DTUNEUI_BUILD_TESTS=ON -DBUILD_TESTING=ON
```

构建测试：

```bash
cmake --build cmake-build-debug --target tuneui_unit_tests -j 3
```

运行全部单元测试：

```bash
ctest --test-dir cmake-build-debug --output-on-failure -L unit
```

也可以直接运行 GoogleTest 可执行文件，按测试套件筛选：

```bash
./cmake-build-debug/tests/tuneui_unit_tests --gtest_list_tests
./cmake-build-debug/tests/tuneui_unit_tests --gtest_filter=LayoutEngine.*
```

Windows 下可在 CLion 的 CMake Profile 中启用 `TUNEUI_BUILD_TESTS` 和 `BUILD_TESTING`，再从 CTest 面板运行。

## 更新原则

新增或修改一个模块的公共行为时，应同步增加或更新对应测试。修复缺陷时，优先添加能够在修复前失败、修复后通过的回归测试。涉及 OpenGL 上下文或真实窗口的行为，不要伪装成纯单元测试，应明确标为集成测试并单独配置运行环境。

## RuntimeReconciler 结构同步回归

`runtime_reconciler_tests.cpp` 还覆盖节点跨父级/Layer 移动、同级重排、节点类型替换、Layer 插入/更新/重排/删除，以及移出节点后删除原 Layer 的情况。重点验证节点 ID 映射、点击回调、运行时属性和子节点实例在可保留场景下不丢失；并验证批次中前面的插入已成功、后面的插入失败时，修正后可从部分进度安全重试。
