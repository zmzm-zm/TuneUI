# 第三方依赖文件

请保留本目录中已有的本地第三方依赖文件。TuneUI 源码包不会覆盖、删除或重新打包你的 `third_party/` 目录。

项目当前要求的目录结构如下：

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

构建时会使用上述头文件目录和三个 C 实现文件。更新 TuneUI 时，请将源码包中的项目文件复制或合并到现有工作目录，不要用源码包里的空 `third_party/` 目录替换本地依赖目录。
