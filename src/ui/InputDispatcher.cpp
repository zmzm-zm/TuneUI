#include <tuneui/ui/InputDispatcher.h>

#include <algorithm>
#include <vector>

#include <tuneui/ui/Widget.h>

namespace tuneui {
namespace {
    bool contains(const Rect& rect, double x, double y) {
        const Rect normalized = normalizeRect(rect);
        return x >= normalized.x && y >= normalized.y &&
                x <= static_cast<double>(normalized.x + normalized.width) &&
                y <= static_cast<double>(normalized.y + normalized.height);
    }

    void collect(Widget& widget, std::vector<Widget*>& output) {
        if (!widget.isVisible()) return;
        output.push_back(&widget);
        for (const auto& child : widget.children()) collect(*child, output);
    }

    Widget* hitTest(Widget& root, double x, double y) {
        std::vector<Widget*> ordered;
        collect(root, ordered);
        std::stable_sort(
            ordered.begin(),
            ordered.end(),
            [](const Widget* a, const Widget* b) {
                if (a->floor() != b->floor()) return a->floor() < b->floor();
                return a->zIndex() < b->zIndex();
            });
        for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
            Widget* widget = *it;
            if (widget->type() != "Button" || !widget->isEnabled()) continue;
            if (const Property* enabled = widget->property("enabled")) {
                if (const auto* value = std::get_if<bool>(&enabled->value); value && !*value) continue;
            }
            if (contains(widget->bounds(), x, y)) return widget;
        }
        return nullptr;
    }

    Widget* find(Widget& root, const std::string& id) {
        return id.empty()? nullptr: root.findById(id);
    }
} // namespace

void InputDispatcher::update(Widget& root, const InputState& input) {
    if (input.focusLost()) {
        reset(root);
        return;
    }
    LayoutEngine::calculate(root);
    Widget* hovered = input.cursorInside()? hitTest(root, input.mouseX(), input.mouseY()): nullptr;
    const std::string nextHovered = hovered? hovered->id(): std::string {};

    if (hoveredId_ != nextHovered) {
        if (Widget* previous = find(root, hoveredId_)) {
            previous->hovered_ = false;
            previous->markPaintDirty();
        }
        hoveredId_ = nextHovered;
        if (hovered) {
            hovered->hovered_ = true;
            hovered->markPaintDirty();
        }
    }

    if (input.mousePressed(MouseButton::Left)) {
        if (Widget* previous = find(root, capturedId_)) {
            previous->pressed_ = false;
            previous->markPaintDirty();
        }
        capturedId_ = hoveredId_;
        if (Widget* captured = find(root, capturedId_)) {
            captured->pressed_ = true;
            captured->markPaintDirty();
        }
    }

    if (input.mouseReleased(MouseButton::Left)) {
        Widget* captured = find(root, capturedId_);
        const bool activate = captured != nullptr && hovered != nullptr &&
                captured == hovered && captured->isEnabled();
        if (captured) {
            captured->pressed_ = false;
            captured->markPaintDirty();
        }
        capturedId_.clear();
        if (activate) captured->invokeClick();
    }
}

void InputDispatcher::reset(Widget& root) {
    if (Widget* hovered = find(root, hoveredId_)) {
        hovered->hovered_ = false;
        hovered->markPaintDirty();
    }
    if (Widget* captured = find(root, capturedId_)) {
        captured->pressed_ = false;
        captured->markPaintDirty();
    }
    hoveredId_.clear();
    capturedId_.clear();
}
} // namespace tuneui
