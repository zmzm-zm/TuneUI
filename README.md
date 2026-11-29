
## JSON UI documents

TuneUI is being migrated to a JSON-first UI document architecture. The first document layer is available under `tuneui/document/Document.h` and supports loading a project manifest, loading referenced page files, validating structural and path constraints, querying nodes, recording revisions/ChangeSets, and saving page/project JSON.

See [docs/JSON_FORMAT.md](docs/JSON_FORMAT.md) for the version 1 file format and examples. Draft 2020-12 schemas are provided in `ui/schemas/`.

The document model is intentionally separate from the existing runtime `Widget` tree. Runtime reconciliation, registered widget property validation, template instantiation, and live socket debugging are later stages; the JSON loader does not yet create or mutate runtime Widgets.


### Current JSON widget rendering milestone

The JSON-to-runtime path can now assign page/layer logical bounds and paint
solid-color `Panel` and `Button` rectangles through `renderWidgetTree`. Text
rendering and interactive control behavior remain future work.
