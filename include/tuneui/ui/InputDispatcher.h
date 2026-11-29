#pragma once

#include <string>

#include <tuneui/platform/InputState.h>

namespace tuneui {

class Widget;

/** Routes frame-based pointer input to interactive widgets in a retained tree. */
class InputDispatcher {
public:
    /** Updates hover/pressed state and invokes click handlers on left-button release. */
    void update(Widget& root, const InputState& input);
    /** Clears capture and hover state, e.g. when changing pages. */
    void reset(Widget& root);
    const std::string& hoveredId() const { return hoveredId_; }
    const std::string& capturedId() const { return capturedId_; }

private:
    std::string hoveredId_;
    std::string capturedId_;
};

} // namespace tuneui
