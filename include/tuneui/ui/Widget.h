#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <tuneui/render/Math.h>
#include <tuneui/ui/Layout.h>
#include <tuneui/ui/Property.h>

namespace tuneui {

class Renderer;
class Font;

/** Base node for TuneUI's retained widget tree. */
class Widget {
public:
    /** Creates a widget with a stable local key; sibling keys must be unique. */
    explicit Widget(std::string type, std::string key);
    virtual ~Widget() = default;

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;
    Widget(Widget&&) = delete;
    Widget& operator=(Widget&&) = delete;

    /** Returns the globally qualified tree ID. */
    const std::string& id() const { return id_; }
    /** Returns the stable key used in the parent's child path. */
    const std::string& key() const { return key_; }
    /** Returns the registered widget type name. */
    const std::string& type() const { return type_; }
    /** Returns the parent, or nullptr for a root widget. */
    Widget* parent() const { return parent_; }
    /** Returns children in insertion order. */
    const std::vector<std::unique_ptr<Widget>>& children() const { return children_; }

    /** Adds a child at the end and assigns its path-based ID. */
    Widget& addChild(std::unique_ptr<Widget> child);
    /** Inserts a child at a specific sibling position. */
    Widget& insertChild(std::unique_ptr<Widget> child, std::size_t index);
    /** Returns the direct child index, or children().size() if not found. */
    std::size_t childIndex(const std::string& key) const;
    /** Copies non-document runtime state to a replacement widget. */
    void copyRuntimeStateTo(Widget& target) const;
    /** Detaches a child by key without destroying it. */
    std::unique_ptr<Widget> removeChild(const std::string& key);
    /** Finds a direct child by stable key. */
    Widget* findChild(const std::string& key);
    /** Finds a descendant by its full path ID. */
    Widget* findById(const std::string& id);

    /** Returns the computed rectangle in logical pixels. */
    const Rect& bounds() const { return computedBounds_; }
    /** Returns mutable layout constraints. Call markLayoutDirty after direct edits. */
    LayoutStyle& layoutStyle() { markLayoutDirty(); return layoutStyle_; }
    /** Returns read-only layout constraints. */
    const LayoutStyle& layoutStyle() const { return layoutStyle_; }

    /** Sets the requested rectangle and invalidates this subtree's layout. */
    void setBounds(const Rect& bounds);
    /** Sets visibility and invalidates rendering when the value changes. */
    void setVisible(bool visible);
    /** Returns whether this widget participates in rendering and hit testing. */
    bool isVisible() const { return visible_; }

    /** Enables/disables pointer interaction. Disabled widgets are skipped by hit testing. */
    void setEnabled(bool enabled);
    bool isEnabled() const { return enabled_; }
    bool isHovered() const { return hovered_; }
    bool isPressed() const { return pressed_; }

    /** Installs a runtime click handler. Handlers are never serialized to JSON. */
    void setOnClick(std::function<void()> handler) { onClick_ = std::move(handler); }
    void invokeClick() { if (enabled_ && onClick_) onClick_(); }
    /** Sets the floor used for coarse render ordering. */
    void setFloor(int floor);
    /** Returns the widget's floor. */
    int floor() const { return floor_; }
    /** Sets z-order within a floor; equal values preserve tree traversal order. */
    void setZIndex(int zIndex);
    /** Returns z-order within its floor. */
    int zIndex() const { return zIndex_; }

    /** Marks layout dirty on this widget and its ancestors. */
    void markLayoutDirty();
    /** Marks visual state dirty on this widget. */
    void markPaintDirty();
    /** Returns whether layout must be recalculated. */
    bool isLayoutDirty() const { return layoutDirty_; }
    /** Returns whether this widget needs repainting. */
    bool isPaintDirty() const { return paintDirty_; }
    /** Clears paint dirtiness after a successful render pass. */
    void clearPaintDirty() { paintDirty_ = false; }

    /** Inserts or replaces a named property. */
    void setProperty(std::string name, PropertyValue value, bool serializable = true,
                     bool affectsLayout = false);
    /** Removes a property and invalidates the affected layout or paint state. */
    bool removeProperty(const std::string& name);
    /** Returns a property by name, or nullptr when absent. */
    const Property* property(const std::string& name) const;
    /** Returns all properties in insertion order. */
    const std::vector<Property>& properties() const { return properties_; }

    /** Draws this node; containers normally leave drawing to subclasses. */
    virtual void render(Renderer& renderer);
    /** Text-aware render pass; preserves compatibility with render(Renderer&) overrides. */
    virtual void render(Renderer& renderer, Font* font);

protected:
    /** Called when a property changes; subclasses may update derived state. */
    virtual void onPropertyChanged(const std::string& name);

private:
    friend class LayoutEngine;
    friend class InputDispatcher;
    void assignPath(const std::string& parentId);
    void markSubtreeLayoutDirty();

    std::string type_;
    std::string key_;
    std::string id_;
    Widget* parent_ = nullptr;
    std::vector<std::unique_ptr<Widget>> children_;
    LayoutStyle layoutStyle_{};
    Rect computedBounds_{};
    std::vector<Property> properties_;
    int floor_ = 0;
    int zIndex_ = 0;
    bool visible_ = true;
    bool enabled_ = true;
    bool hovered_ = false;
    bool pressed_ = false;
    std::function<void()> onClick_;
    bool layoutDirty_ = true;
    bool paintDirty_ = true;
};

/** Renders a visible widget tree in floor, z-index, then stable tree order. */
void renderWidgetTree(Widget& root, Renderer& renderer, Font* font = nullptr);

} // namespace tuneui
