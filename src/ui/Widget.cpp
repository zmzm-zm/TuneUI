#include <tuneui/ui/Widget.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

#include <tuneui/render/Renderer.h>
#include <tuneui/render/Font.h>
#include <tuneui/ui/Layout.h>

namespace tuneui {
namespace {

std::string escapePathSegment(const std::string& value) {
    std::string result;
    result.reserve(value.size());
    for (const char ch : value) {
        if (ch == '%' || ch == '/') {
            constexpr char Hex[] = "0123456789ABCDEF";
            const auto byte = static_cast<unsigned char>(ch);
            result.push_back('%');
            result.push_back(Hex[(byte >> 4) & 0x0F]);
            result.push_back(Hex[byte & 0x0F]);
        } else {
            result.push_back(ch);
        }
    }
    return result;
}

void collectWidgets(Widget& widget, std::vector<Widget*>& output) {
    if (!widget.isVisible()) return;
    output.push_back(&widget);
    for (const auto& child : widget.children()) collectWidgets(*child, output);
}

} // namespace

Widget::Widget(std::string type, std::string key)
    : type_(std::move(type)), key_(std::move(key)) {
    if (type_.empty() || key_.empty()) {
        throw std::invalid_argument("Widget type and key must not be empty");
    }
    id_ = escapePathSegment(key_);
}

Widget& Widget::addChild(std::unique_ptr<Widget> child) {
    return insertChild(std::move(child), children_.size());
}

Widget& Widget::insertChild(std::unique_ptr<Widget> child, std::size_t index) {
    if (!child) throw std::invalid_argument("Cannot add a null child widget");
    if (child.get() == this || child->parent_) {
        throw std::invalid_argument("Widget is already attached or creates a cycle");
    }
    if (findChild(child->key_)) {
        throw std::invalid_argument("Sibling widget keys must be unique: " + child->key_);
    }
    if (index > children_.size()) {
        throw std::out_of_range("Child insertion index is out of range");
    }

    child->parent_ = this;
    child->assignPath(id_);
    Widget& result = *child;
    children_.insert(children_.begin() + static_cast<std::ptrdiff_t>(index), std::move(child));
    markLayoutDirty();
    markPaintDirty();
    return result;
}

std::size_t Widget::childIndex(const std::string& key) const {
    for (std::size_t index = 0; index < children_.size(); ++index) {
        if (children_[index]->key_ == key) return index;
    }
    return children_.size();
}

void Widget::copyRuntimeStateTo(Widget& target) const {
    target.onClick_ = onClick_;
    target.visible_ = visible_;
    target.enabled_ = enabled_;
    target.floor_ = floor_;
    target.zIndex_ = zIndex_;
    target.hovered_ = false;
    target.pressed_ = false;

    for (const Property& item : properties_) {
        if (!item.serializable) {
            target.setProperty(item.name, item.value, false, item.affectsLayout);
        }
    }
}

std::unique_ptr<Widget> Widget::removeChild(const std::string& key) {
    const auto it = std::find_if(children_.begin(), children_.end(), [&](const auto& child) {
        return child->key_ == key;
    });
    if (it == children_.end()) return nullptr;
    std::unique_ptr<Widget> result = std::move(*it);
    children_.erase(it);
    result->parent_ = nullptr;
    result->assignPath({});
    markLayoutDirty();
    markPaintDirty();
    return result;
}

Widget* Widget::findChild(const std::string& key) {
    for (const auto& child : children_) if (child->key_ == key) return child.get();
    return nullptr;
}

Widget* Widget::findById(const std::string& targetId) {
    if (id_ == targetId) return this;
    for (const auto& child : children_) {
        if (Widget* found = child->findById(targetId)) return found;
    }
    return nullptr;
}

void Widget::setBounds(const Rect& bounds) {
    if (rectsEqual(layoutStyle_.bounds, bounds)) return;
    layoutStyle_.bounds = bounds;
    markLayoutDirty();
}

void Widget::setVisible(bool visible) {
    if (visible_ == visible) return;
    visible_ = visible;
    markPaintDirty();
    if (parent_) parent_->markPaintDirty();
}

void Widget::setEnabled(bool enabled) {
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    if (!enabled_) {
        hovered_ = false;
        pressed_ = false;
    }
    markPaintDirty();
}

void Widget::setFloor(int floor) {
    if (floor_ == floor) return;
    floor_ = floor;
    markPaintDirty();
    if (parent_) parent_->markPaintDirty();
}

void Widget::setZIndex(int zIndex) {
    if (zIndex_ == zIndex) return;
    zIndex_ = zIndex;
    markPaintDirty();
    if (parent_) parent_->markPaintDirty();
}

void Widget::markLayoutDirty() {
    layoutDirty_ = true;
    markSubtreeLayoutDirty();
    markPaintDirty();
    if (parent_) parent_->markLayoutDirty();
}

void Widget::markSubtreeLayoutDirty() {
    layoutDirty_ = true;
    for (const auto& child : children_) child->markSubtreeLayoutDirty();
}

void Widget::markPaintDirty() {
    paintDirty_ = true;
}

void Widget::setProperty(std::string name, PropertyValue value, bool serializable,
                         bool affectsLayout) {
    if (name.empty()) throw std::invalid_argument("Property name must not be empty");
    const auto it = std::find_if(properties_.begin(), properties_.end(), [&](const Property& item) {
        return item.name == name;
    });
    if (it == properties_.end()) {
        properties_.push_back(Property{std::move(name), std::move(value), serializable, affectsLayout});
        onPropertyChanged(properties_.back().name);
        if (affectsLayout) markLayoutDirty();
        return;
    }
    it->value = std::move(value);
    it->serializable = serializable;
    it->affectsLayout = affectsLayout;
    onPropertyChanged(it->name);
    if (affectsLayout) markLayoutDirty();
}

bool Widget::removeProperty(const std::string& name) {
    const auto it = std::find_if(
        properties_.begin(),
        properties_.end(),
        [&](const Property& item) { return item.name == name; });
    if (it == properties_.end()) return false;

    const bool affectsLayout = it->affectsLayout;
    const std::string removedName = it->name;
    properties_.erase(it);
    onPropertyChanged(removedName);
    if (affectsLayout) markLayoutDirty();
    else markPaintDirty();
    return true;
}

const Property* Widget::property(const std::string& name) const {
    for (const Property& item : properties_) if (item.name == name) return &item;
    return nullptr;
}

void Widget::render(Renderer& renderer) {
    // Any widget with a Color-valued background property paints its bounds.
    const char* stateProperty = !enabled_ ? "disabledBackground"
        : (pressed_ ? "pressedBackground" : (hovered_ ? "hoverBackground" : "background"));
    const Property* background = property(stateProperty);
    if (background == nullptr && stateProperty[0] != 'b')
        background = property("background");
    if (background != nullptr) {
        if (const auto* color = std::get_if<Color>(&background->value))
            renderer.drawRect(computedBounds_, *color);
    }
}

void Widget::render(Renderer& renderer, Font* font) {
    // Preserve existing custom widgets overriding render(Renderer&).
    render(renderer);
    const Property* textProperty = property("text");
    if (font != nullptr && textProperty != nullptr) {
        if (const auto* text = std::get_if<std::string>(&textProperty->value); text && !text->empty()) {
            Color textColor(0.92f, 0.94f, 0.98f, 1.0f);
            if (const Property* color = property("color")) {
                if (const auto* value = std::get_if<Color>(&color->value)) textColor = *value;
            }
            if (const Property* color = property("textColor")) {
                if (const auto* value = std::get_if<Color>(&color->value)) textColor = *value;
            }
            float scale = 16.0f / font->pixelHeight();
            if (const Property* size = property("fontSize")) {
                if (const auto* value = std::get_if<double>(&size->value))
                    scale = static_cast<float>(*value) / font->pixelHeight();
            }
            const float textHeight = font->lineHeight() * scale;
            const float horizontalPadding = 10.0f;
            float textX = computedBounds_.x + horizontalPadding;
            const float measuredWidth = font->measureText(*text, scale);
            std::string alignment = type_ == "Button" ? "center" : "left";
            if (const Property* align = property("textAlign")) {
                if (const auto* value = std::get_if<std::string>(&align->value)) alignment = *value;
            }
            if (alignment == "center")
                textX = computedBounds_.x + std::max(0.0f, (computedBounds_.width - measuredWidth) * 0.5f);
            else if (alignment == "right")
                textX = computedBounds_.x + std::max(0.0f, computedBounds_.width - measuredWidth - horizontalPadding);

            float textY = computedBounds_.y + 6.0f;
            if (type_ == "Button")
                textY = computedBounds_.y + std::max(0.0f, (computedBounds_.height - textHeight) * 0.5f);
            renderer.pushScissor(computedBounds_);
            font->drawText(renderer, *text, textX, textY, textColor, scale,
                           std::max(0.0f, computedBounds_.width - horizontalPadding * 2.0f));
            renderer.popScissor();
        }
    }
}
void Widget::onPropertyChanged(const std::string&) { markPaintDirty(); }

void Widget::assignPath(const std::string& parentId) {
    id_ = parentId.empty() ? escapePathSegment(key_)
                           : parentId + "/" + escapePathSegment(key_);
    for (const auto& child : children_) child->assignPath(id_);
}

void renderWidgetTree(Widget& root, Renderer& renderer, Font* font) {
    LayoutEngine::calculate(root);
    std::vector<Widget*> ordered;
    collectWidgets(root, ordered);
    std::stable_sort(ordered.begin(), ordered.end(), [](const Widget* lhs, const Widget* rhs) {
        if (lhs->floor() != rhs->floor()) return lhs->floor() < rhs->floor();
        return lhs->zIndex() < rhs->zIndex();
    });
    for (Widget* widget : ordered) {
        widget->render(renderer, font);
        widget->clearPaintDirty();
    }
}

} // namespace tuneui
