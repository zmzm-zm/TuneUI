# Built-in widgets (Phase 2.3)

This directory is intentionally reserved for the built-in controls listed in `../../../TODO.md`.

Implement each control as a separate public header/source pair. Derive controls from
`tuneui::Widget`, keep rendering in `render(Renderer&)`, and use the base property and
layout invalidation APIs. No control implementation is included in this phase.
