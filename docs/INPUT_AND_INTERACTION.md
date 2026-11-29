# Input and interaction

TuneUI separates platform input collection from widget interaction:

```text
GLFW callbacks -> Window::input() -> InputDispatcher -> Widget state / click handler
```

`InputState` stores frame-based mouse and keyboard state. The application polls the window, updates the dispatcher, renders, then calls `InputState::endFrame()` once after consuming input.

## Pointer interaction

```cpp
tuneui::InputDispatcher dispatcher;

while (!window.shouldClose()) {
    window.pollEvents();
    dispatcher.update(*runtime.root, window.input());

    // render...

    window.input().endFrame();
}
```

Only widgets whose type is `Button` are pointer targets in this first implementation. Hit testing uses logical-pixel widget bounds and resolves overlaps by descending floor, z-index, and stable tree order. A click is invoked only when the left button is released over the same button on which it was pressed. Dragging outside cancels activation. Losing window focus clears hover and press capture.

Runtime callbacks are attached in C++; they are intentionally not part of JSON because executable code must not be loaded from UI documents:

```cpp
if (auto* button = runtime.root->findById("main/primaryAction")) {
    button->setOnClick([] {
        // Application action.
    });
}
```

`setOnClick` is available on `Widget`, but only enabled `Button` widgets are activated by `InputDispatcher`.

## Button states

`Widget` exposes `isHovered()`, `isPressed()`, and `isEnabled()`. Rendering checks these optional color properties in order:

- `disabledBackground`
- `pressedBackground`
- `hoverBackground`
- `background`

The state-specific color falls back to `background` if it is not supplied. JSON's `enabled` property initializes runtime enabled state. Application code can later call `setEnabled(false)`.

## Current limitations

- Pointer hit testing only; keyboard focus, tab navigation, accessibility, and text input widgets are not implemented yet.
- Only `Button` is an interactive target; general pointer events and event bubbling are future work.
- Clipping is not considered by hit testing yet.
- Callbacks are runtime-only and must be rebound when a runtime tree is rebuilt.
