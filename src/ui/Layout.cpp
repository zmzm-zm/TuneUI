#include <tuneui/ui/Layout.h>

#include <algorithm>
#include <vector>

#include <tuneui/ui/Widget.h>

namespace tuneui {
namespace {
    Rect contentBounds(const Rect& bounds, const BoxModel& box) {
        const float left = box.borderLeft + box.paddingLeft;
        const float top = box.borderTop + box.paddingTop;
        const float right = box.borderRight + box.paddingRight;
        const float bottom = box.borderBottom + box.paddingBottom;
        return Rect {
            bounds.x + left, bounds.y + top,
            std::max(0.0f, bounds.width - left - right),
            std::max(0.0f, bounds.height - top - bottom)
        };
    }
} // namespace

void LayoutEngine::calculate(Widget& root) {
    const Rect rootBounds = root.layoutStyle_.bounds;
    calculateWidget(root, rootBounds, false);
}

void LayoutEngine::calculateWidget(Widget& widget, const Rect& assignedBounds, bool force) {
    const bool recalculate = force || widget.layoutDirty_ ||
            !rectsEqual(widget.computedBounds_, assignedBounds);
    if (!recalculate) return;

    widget.computedBounds_ = assignedBounds;
    widget.layoutDirty_ = false;
    const Rect content = contentBounds(assignedBounds, widget.layoutStyle_.box);
    const auto& children = widget.children_;

    if (widget.layoutStyle_.mode == LayoutMode::Absolute) {
        for (const auto& child : children) {
            const Rect& requested = child->layoutStyle_.bounds;
            const BoxModel& box = child->layoutStyle_.box;
            const Rect childBounds {
                content.x + requested.x + box.marginLeft,
                content.y + requested.y + box.marginTop,
                std::max(0.0f, requested.width - box.marginLeft - box.marginRight),
                std::max(0.0f, requested.height - box.marginTop - box.marginBottom)
            };
            calculateWidget(*child, childBounds, true);
        }
        return;
    }

    float cursor = widget.layoutStyle_.mode == LayoutMode::Horizontal? content.x: content.y;
    for (const auto& child : children) {
        const Rect& requested = child->layoutStyle_.bounds;
        const BoxModel& box = child->layoutStyle_.box;
        Rect childBounds = requested;
        if (widget.layoutStyle_.mode == LayoutMode::Horizontal) {
            childBounds = Rect {
                cursor + box.marginLeft, content.y + box.marginTop,
                std::max(0.0f, requested.width - box.marginLeft - box.marginRight),
                std::max(0.0f, content.height - box.marginTop - box.marginBottom)
            };
            cursor += requested.width + box.marginLeft + box.marginRight + widget.layoutStyle_.spacing;
        } else {
            childBounds = Rect {
                content.x + box.marginLeft, cursor + box.marginTop,
                std::max(0.0f, content.width - box.marginLeft - box.marginRight),
                std::max(0.0f, requested.height - box.marginTop - box.marginBottom)
            };
            cursor += requested.height + box.marginTop + box.marginBottom + widget.layoutStyle_.spacing;
        }
        calculateWidget(*child, childBounds, true);
    }
}
} // namespace tuneui
