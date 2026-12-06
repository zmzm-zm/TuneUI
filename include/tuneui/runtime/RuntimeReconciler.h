#pragma once

#include <string>
#include <vector>

#include <tuneui/document/Document.h>
#include <tuneui/widgets/WidgetFactory.h>

namespace tuneui {

/** Applies a document's pending changes to its retained runtime widget tree. */
class RuntimeReconciler {
public:
    /**
     * Synchronizes one active page without rebuilding unchanged widgets.
     * Pending changes are consumed only after the complete supported batch succeeds.
     */
    bool reconcile(
        UIDocument& document,
        const std::string& pageId,
        const WidgetFactory& factory,
        RuntimeTree& runtime,
        std::vector<std::string>& errors) const;
};

} // namespace tuneui
