#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace tuneui {

using Json = nlohmann::json;
using NodeId = std::string;

struct DocumentError {
    std::string message;
    std::filesystem::path file;
    std::string pointer;
};

struct NodeData {
    NodeId id;
    std::string type;
    Json layout = Json::object();
    Json properties = Json::object();
    Json events = Json::object();
    Json extensions = Json::object();
    std::vector<NodeData> children;
};

struct LayerData {
    std::string id;
    int zIndex = 0;
    bool clip = false;
    Json layout = Json::object();
    std::vector<NodeData> children;
};

struct PageData {
    std::string id;
    Json background = Json::array({0.0, 0.0, 0.0, 0.0});
    std::vector<LayerData> layers;
    std::filesystem::path source;
};

struct ResourceData {
    std::string id;
    std::string type;
    std::filesystem::path path;
};

struct ComponentData {
    std::string id;
    std::filesystem::path source;
    Json parameters = Json::object();
};

struct DocumentData {
    int formatVersion = 1;
    std::string name;
    Json designSize = Json::array({1280, 720});
    Json settings = Json::object();
    std::string defaultFont;
    std::string startupPage;
    std::vector<ResourceData> resources;
    std::vector<ComponentData> components;
    std::vector<PageData> pages;
    std::filesystem::path projectFile;
    std::filesystem::path rootDirectory;
};

struct ChangeSet {
    enum class Kind {
        PropertyChanged,
        PropertyRemoved,
        LayoutChanged,
        NodeInserted,
        NodeRemoved,
        NodeMoved,
        NodeTypeChanged,
        LayerInserted,
        LayerRemoved,
        LayerMoved,
        LayerChanged
    };
    struct Change {
        Kind kind;
        NodeId nodeId;
        std::string path;
        Json value;
    };
    std::uint64_t revision = 0;
    std::vector<Change> changes;
    bool empty() const { return changes.empty(); }
};

class UIDocument {
public:
    UIDocument() = default;

    bool load(const std::filesystem::path& projectFile);
    bool save();
    bool saveAs(const std::filesystem::path& projectFile);

    const DocumentData& data() const { return data_; }
    const std::vector<DocumentError>& errors() const { return errors_; }
    std::uint64_t revision() const { return revision_; }
    bool isLoaded() const { return loaded_; }

    const NodeData* findNode(const NodeId& id) const;
    NodeData* findNode(const NodeId& id);
    const PageData* findPage(const std::string& id) const;
    /**
     * Returns all unconsumed changes in mutation order.
     * The set accumulates until takeChangeSet() is called.
     */
    const ChangeSet& lastChangeSet() const { return lastChangeSet_; }
    /** Preferred name for the accumulated, not-yet-consumed change set. */
    const ChangeSet& pendingChangeSet() const { return lastChangeSet_; }
    /** Moves out and clears the accumulated change set. */
    ChangeSet takeChangeSet();
    /** Clears pending changes only when no newer revision has been recorded. */
    bool clearChangeSet(std::uint64_t expectedRevision);

    bool setProperty(const NodeId& id, const std::string& name, Json value);
    /** Removes a serialized property and records PropertyRemoved. */
    bool removeProperty(const NodeId& id, const std::string& name);
    bool setLayout(const NodeId& id, Json layout);
    bool insertNode(const std::string& pageId, const std::string& layerId,
                    const NodeId& parentId, NodeData node);
    bool removeNode(const NodeId& id);
    /** Changes a node's registered widget type; runtime replacement is reconciled later. */
    bool setNodeType(const NodeId& id, std::string type);
    /** Moves a node to a layer root or parent child list. Index is measured after detachment. */
    bool moveNode(
        const NodeId& id,
        const std::string& targetPageId,
        const std::string& targetLayerId,
        const NodeId& targetParentId = {},
        std::size_t index = static_cast<std::size_t>(-1));

    /** Inserts a layer at index; the default appends it to the page. */
    bool insertLayer(
        const std::string& pageId,
        LayerData layer,
        std::size_t index = static_cast<std::size_t>(-1));
    bool removeLayer(const std::string& pageId, const std::string& layerId);
    /** Moves a layer within its page. Index is measured after detachment. */
    bool moveLayer(const std::string& pageId, const std::string& layerId, std::size_t index);
    bool setLayerZIndex(const std::string& pageId, const std::string& layerId, int zIndex);
    bool setLayerClip(const std::string& pageId, const std::string& layerId, bool clip);
    bool setLayerLayout(const std::string& pageId, const std::string& layerId, Json layout);

private:
    DocumentData data_;
    std::vector<DocumentError> errors_;
    std::uint64_t revision_ = 0;
    bool loaded_ = false;
    ChangeSet lastChangeSet_;

    bool loadProject(const std::filesystem::path& projectFile, DocumentData& output);
    bool validate(DocumentData& document);
    bool saveDocument(const DocumentData& document);
    NodeData* findNodeIn(NodeData& node, const NodeId& id) const;
    const NodeData* findNodeIn(const NodeData& node, const NodeId& id) const;
    void beginChange();
    void addError(std::string message, std::filesystem::path file = {}, std::string pointer = {});
};

} // namespace tuneui
