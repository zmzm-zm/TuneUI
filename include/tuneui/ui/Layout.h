#pragma once

#include <cstdint>

#include <tuneui/render/Math.h>

namespace tuneui {

class Widget;

/** Supported layout algorithms for a container's direct children. */
enum class LayoutMode {
    Absolute,
    Horizontal,
    Vertical,
};

/** Basic box-model values, expressed in logical UI pixels. */
struct BoxModel {
    float marginLeft = 0.0f;
    float marginTop = 0.0f;
    float marginRight = 0.0f;
    float marginBottom = 0.0f;
    float paddingLeft = 0.0f;
    float paddingTop = 0.0f;
    float paddingRight = 0.0f;
    float paddingBottom = 0.0f;
    float borderLeft = 0.0f;
    float borderTop = 0.0f;
    float borderRight = 0.0f;
    float borderBottom = 0.0f;
};

/** Layout constraints owned by each Widget. */
struct LayoutStyle {
    Rect bounds{};
    BoxModel box{};
    LayoutMode mode = LayoutMode::Absolute;
    float spacing = 0.0f;
};

/** Computes cached widget bounds for absolute and simple linear layouts. */
class LayoutEngine {
public:
    /** Recomputes dirty layout subtrees rooted at root. */
    static void calculate(Widget& root);

private:
    static void calculateWidget(Widget& widget, const Rect& assignedBounds, bool force);
};

} // namespace tuneui
