# TuneUI JSON project format (version 1)

TuneUI projects use a hybrid file layout. `project.json` is the project manifest; each page and reusable component is stored in its own JSON file.

```text
MyApplication/
└── ui/
    ├── project.json
    ├── pages/
    │   ├── main.json
    │   └── settings.json
    ├── components/
    │   └── toolbar.json
    ├── assets/
    └── schemas/
```

## project.json

```json
{
  "format": "tuneui",
  "version": 1,
  "name": "MyApplication",
  "designSize": [1280, 720],
  "settings": { "scaleMode": "fit", "defaultFont": "ui-font" },
  "resources": {
    "ui-font": { "type": "font", "path": "assets/inter.ttf" },
    "logo": { "type": "texture", "path": "assets/logo.png" }
  },
  "components": [
    { "id": "toolbar", "source": "components/toolbar.json", "parameters": { "title": "Editor" } }
  ],
  "pages": [
    { "id": "main", "source": "pages/main.json" },
    { "id": "settings", "source": "pages/settings.json" }
  ],
  "startupPage": "main"
}
```

Resource and document paths are relative to the directory containing `project.json`. Absolute paths and paths escaping that directory are rejected.

## Page file

```json
{
  "id": "main",
  "background": [0.06, 0.07, 0.09, 1.0],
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
          "layout": { "mode": "absolute", "position": [24, 20], "size": [300, 48] },
          "properties": { "text": "TuneUI", "fontSize": 28, "color": [1, 1, 1, 1] },
          "events": {},
          "children": []
        }
      ]
    }
  ]
}
```

## Layout v1

- `absolute`: uses `position` and `size`.
- `horizontal`: places children in a row.
- `vertical`: places children in a column.
- A dimension is a non-negative number, `fit`, or `fill`.
- `spacing`, `padding`, `margin`, and `align` are reserved layout vocabulary for the layout engine integration stage.

The first document layer deliberately stores layout as JSON data. Runtime interpretation is owned by the later LayoutEngine integration, not by the JSON loader.

## Widget nodes

Every node has a stable `id` and registered `type`. `properties`, `events`, and `layout` are objects. Custom properties are validated by the registered widget descriptor in the WidgetRegistry stage. Unknown extension data belongs under `extensions`, not at the node root.

## Validation

The `ui/schemas` directory contains JSON Schema Draft 2020-12 files. The C++ document loader currently performs syntax, structural, path-containment, duplicate-ID, and reference checks. A full Draft 2020-12 validator and registry-driven property validation are separate integration tasks; the presence of schema files does not mean the C++ loader currently executes them.
