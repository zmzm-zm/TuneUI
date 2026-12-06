#include <tuneui/document/Document.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <set>
#include <system_error>
#include <utility>

namespace tuneui {
namespace fs = std::filesystem;
namespace {

bool readJson(const fs::path& path, Json& out, std::string& error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) { error = "Unable to open JSON file"; return false; }
    try { input >> out; }
    catch (const std::exception& e) { error = e.what(); return false; }
    if (!out.is_object()) { error = "JSON root must be an object"; return false; }
    return true;
}

bool isInside(const fs::path& root, const fs::path& candidate) {
    auto r = root.lexically_normal();
    auto c = candidate.lexically_normal();
    auto ri = r.begin();
    auto ci = c.begin();
    for (; ri != r.end(); ++ri, ++ci) if (ci == c.end() || *ri != *ci) return false;
    return true;
}

bool resolveProjectPath(const fs::path& root, const fs::path& relative, fs::path& result) {
    if (relative.empty() || relative.is_absolute()) return false;
    std::error_code ec;
    const fs::path canonicalRoot = fs::weakly_canonical(root, ec);
    if (ec) return false;
    result = fs::weakly_canonical(canonicalRoot / relative, ec);
    if (ec) return false;
    return isInside(canonicalRoot, result);
}

bool parseNode(const Json& json, NodeData& node, std::string& error) {
    if (!json.is_object()) { error = "Widget must be an object"; return false; }
    if (!json.contains("id") || !json["id"].is_string() || json["id"].get<std::string>().empty()) {
        error = "Widget requires a non-empty string 'id'"; return false;
    }
    if (!json.contains("type") || !json["type"].is_string() || json["type"].get<std::string>().empty()) {
        error = "Widget requires a non-empty string 'type'"; return false;
    }
    node.id = json["id"].get<std::string>();
    node.type = json["type"].get<std::string>();
    for (const char* key : {"layout", "properties", "events", "extensions"}) {
        if (json.contains(key) && !json[key].is_object()) { error = std::string("Widget '") + key + "' must be an object"; return false; }
    }
    if (json.contains("layout")) node.layout = json["layout"];
    if (json.contains("properties")) node.properties = json["properties"];
    if (json.contains("events")) node.events = json["events"];
    if (json.contains("extensions")) node.extensions = json["extensions"];
    if (json.contains("children")) {
        if (!json["children"].is_array()) { error = "Widget children must be an array"; return false; }
        for (const auto& childJson : json["children"]) {
            NodeData child;
            if (!parseNode(childJson, child, error)) return false;
            node.children.push_back(std::move(child));
        }
    }
    return true;
}

Json serializeNode(const NodeData& node) {
    Json result = {{"id", node.id}, {"type", node.type}, {"layout", node.layout},
                   {"properties", node.properties}, {"events", node.events}, {"children", Json::array()}};
    if (!node.extensions.empty()) result["extensions"] = node.extensions;
    for (const auto& child : node.children) result["children"].push_back(serializeNode(child));
    return result;
}

struct MutableNodeLocation {
    NodeData* node = nullptr;
    std::vector<NodeData>* siblings = nullptr;
    std::size_t index = 0;
};

bool findMutableNode(std::vector<NodeData>& nodes, const NodeId& id, MutableNodeLocation& result) {
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        NodeData& node = nodes[index];
        if (node.id == id) {
            result = {&node, &nodes, index};
            return true;
        }
        if (findMutableNode(node.children, id, result)) return true;
    }
    return false;
}

bool subtreeContains(const NodeData& node, const NodeId& id) {
    if (node.id == id) return true;
    for (const NodeData& child : node.children) {
        if (subtreeContains(child, id)) return true;
    }
    return false;
}

std::vector<NodeData>* findLayerNodeContainer(
    PageData& page,
    const std::string& layerId,
    const NodeId& parentId) {
    auto layer = std::find_if(page.layers.begin(), page.layers.end(),
        [&](const LayerData& item) { return item.id == layerId; });
    if (layer == page.layers.end()) return nullptr;
    if (parentId.empty()) return &layer->children;

    MutableNodeLocation parentLocation;
    if (!findMutableNode(layer->children, parentId, parentLocation)) return nullptr;
    return &parentLocation.node->children;
}

bool collectUniqueNodeIds(
    const NodeData& node,
    std::set<NodeId>& ids,
    const std::set<NodeId>& existing) {
    if (node.id.empty() || node.type.empty() || existing.contains(node.id) || !ids.insert(node.id).second) {
        return false;
    }
    for (const NodeData& child : node.children) {
        if (!collectUniqueNodeIds(child, ids, existing)) return false;
    }
    return true;
}

} // namespace

void UIDocument::addError(std::string message, fs::path file, std::string pointer) {
    errors_.push_back({std::move(message), std::move(file), std::move(pointer)});
}

bool UIDocument::load(const fs::path& projectFile) {
    errors_.clear();
    DocumentData candidate;
    if (!loadProject(projectFile, candidate) || !validate(candidate)) return false;
    data_ = std::move(candidate);
    loaded_ = true;
    revision_ = 0;
    lastChangeSet_ = {};
    return true;
}

bool UIDocument::loadProject(const fs::path& projectFile, DocumentData& output) {
    std::error_code ec;
    const fs::path absoluteProject = fs::absolute(projectFile, ec).lexically_normal();
    if (ec) { addError("Unable to resolve project path: " + ec.message(), projectFile); return false; }
    output.projectFile = absoluteProject;
    output.rootDirectory = absoluteProject.parent_path();

    Json project;
    std::string error;
    if (!readJson(absoluteProject, project, error)) { addError(error, absoluteProject); return false; }
    if (project.value("format", std::string{}) != "tuneui") { addError("Project format must be 'tuneui'", absoluteProject, "/format"); return false; }
    output.formatVersion = project.value("version", 1);
    output.name = project.value("name", absoluteProject.parent_path().filename().string());
    if (project.contains("designSize")) output.designSize = project["designSize"];
    if (project.contains("settings")) {
        if (!project["settings"].is_object()) { addError("settings must be an object", absoluteProject, "/settings"); return false; }
        output.settings = project["settings"];
        output.defaultFont = output.settings.value("defaultFont", std::string{});
    }
    output.startupPage = project.value("startupPage", std::string{});

    if (project.contains("resources")) {
        if (!project["resources"].is_object()) { addError("resources must be an object", absoluteProject, "/resources"); return false; }
        for (auto it = project["resources"].begin(); it != project["resources"].end(); ++it) {
            if (!it.value().is_object() || !it.value().contains("type") || !it.value()["type"].is_string() ||
                !it.value().contains("path") || !it.value()["path"].is_string()) {
                addError("Each resource requires string type and path", absoluteProject, "/resources/" + it.key()); return false;
            }
            output.resources.push_back({it.key(), it.value()["type"].get<std::string>(), it.value()["path"].get<std::string>()});
        }
    }

    auto loadReferences = [&](const char* key, bool component) -> bool {
        if (!project.contains(key)) return true;
        if (!project[key].is_array()) { addError(std::string(key) + " must be an array", absoluteProject, std::string("/") + key); return false; }
        for (const auto& item : project[key]) {
            if (!item.is_object() || !item.contains("id") || !item["id"].is_string() ||
                !item.contains("source") || !item["source"].is_string()) {
                addError(std::string(key) + " entries require string id and source", absoluteProject, std::string("/") + key); return false;
            }
            fs::path resolved;
            if (!resolveProjectPath(output.rootDirectory, item["source"].get<std::string>(), resolved)) {
                addError("Referenced path must be relative and remain inside the project directory", absoluteProject, std::string("/") + key); return false;
            }
            if (component) {
                ComponentData c{item["id"].get<std::string>(), resolved, item.value("parameters", Json::object())};
                if (!c.parameters.is_object()) { addError("Component parameters must be an object", absoluteProject); return false; }
                output.components.push_back(std::move(c));
            } else {
                Json pageJson;
                if (!readJson(resolved, pageJson, error)) { addError(error, resolved); return false; }
                PageData page;
                page.id = pageJson.value("id", item["id"].get<std::string>());
                if (page.id != item["id"].get<std::string>()) {
                    addError("Page id does not match its project manifest entry", resolved, "/id"); return false;
                }
                page.source = resolved;
                if (pageJson.contains("background")) page.background = pageJson["background"];
                if (pageJson.contains("layers")) {
                    if (!pageJson["layers"].is_array()) { addError("Page layers must be an array", resolved, "/layers"); return false; }
                    for (const auto& layerJson : pageJson["layers"]) {
                        if (!layerJson.is_object() || !layerJson.contains("id") || !layerJson["id"].is_string()) {
                            addError("Layer requires a string id", resolved, "/layers"); return false;
                        }
                        LayerData layer;
                        layer.id = layerJson["id"].get<std::string>();
                        layer.zIndex = layerJson.value("zIndex", 0);
                        layer.clip = layerJson.value("clip", false);
                        if (layerJson.contains("layout")) layer.layout = layerJson["layout"];
                        if (layerJson.contains("children")) {
                            if (!layerJson["children"].is_array()) { addError("Layer children must be an array", resolved); return false; }
                            for (const auto& nodeJson : layerJson["children"]) {
                                NodeData node;
                                if (!parseNode(nodeJson, node, error)) { addError(error, resolved); return false; }
                                layer.children.push_back(std::move(node));
                            }
                        }
                        page.layers.push_back(std::move(layer));
                    }
                }
                output.pages.push_back(std::move(page));
            }
        }
        return true;
    };

    return loadReferences("components", true) && loadReferences("pages", false);
}

bool UIDocument::validate(DocumentData& document) {
    if (document.formatVersion != 1) { addError("Unsupported TuneUI project version: " + std::to_string(document.formatVersion), document.projectFile, "/version"); return false; }
    if (!document.designSize.is_array() || document.designSize.size() != 2 || !document.designSize[0].is_number() || !document.designSize[1].is_number() ||
        document.designSize[0].get<double>() <= 0 || document.designSize[1].get<double>() <= 0) {
        addError("designSize must be [positiveWidth, positiveHeight]", document.projectFile, "/designSize"); return false;
    }
    if (document.pages.empty()) { addError("A project must declare at least one page", document.projectFile, "/pages"); return false; }
    std::set<std::string> resourceIds, componentIds, pageIds, nodeIds;
    for (const auto& resource : document.resources) {
        if (resource.id.empty() || !resourceIds.insert(resource.id).second) { addError("Duplicate or empty resource id", document.projectFile); return false; }
        fs::path resolved;
        if (!resolveProjectPath(document.rootDirectory, resource.path, resolved)) { addError("Resource path must be relative and remain inside the project directory", document.projectFile, "/resources/" + resource.id); return false; }
        if (!fs::exists(resolved)) { addError("Resource file does not exist: " + resolved.string(), document.projectFile, "/resources/" + resource.id); return false; }
    }
    for (const auto& component : document.components) {
        if (component.id.empty() || !componentIds.insert(component.id).second) { addError("Duplicate or empty component id", document.projectFile); return false; }
        if (!fs::exists(component.source)) { addError("Component file does not exist", component.source); return false; }
        Json componentJson; std::string error;
        if (!readJson(component.source, componentJson, error)) { addError(error, component.source); return false; }
    }
    auto validateNode = [&](auto&& self, const NodeData& node) -> bool {
        if (!nodeIds.insert(node.id).second) { addError("Duplicate widget id: " + node.id); return false; }
        for (const auto& child : node.children) if (!self(self, child)) return false;
        return true;
    };
    for (const auto& page : document.pages) {
        if (page.id.empty() || !pageIds.insert(page.id).second) { addError("Duplicate or empty page id", page.source); return false; }
        std::set<std::string> layerIds;
        for (const auto& layer : page.layers) {
            if (layer.id.empty() || !layerIds.insert(layer.id).second) { addError("Duplicate or empty layer id", page.source); return false; }
            for (const auto& node : layer.children) if (!validateNode(validateNode, node)) return false;
        }
    }
    if (!document.startupPage.empty() && !pageIds.contains(document.startupPage)) { addError("startupPage does not reference a declared page", document.projectFile, "/startupPage"); return false; }
    if (!document.defaultFont.empty() && !resourceIds.contains(document.defaultFont)) { addError("defaultFont does not reference a declared resource", document.projectFile, "/settings/defaultFont"); return false; }
    return true;
}

bool UIDocument::save() { if (!loaded_) { errors_.clear(); addError("No project is loaded"); return false; } return saveDocument(data_); }
bool UIDocument::saveAs(const fs::path& projectFile) {
    if (!loaded_) { errors_.clear(); addError("No project is loaded"); return false; }
    errors_.clear();
    DocumentData copy = data_;
    const fs::path newProject = fs::absolute(projectFile).lexically_normal();
    const fs::path newRoot = newProject.parent_path();
    try {
        for (auto& page : copy.pages) {
            const fs::path relative = fs::relative(page.source, data_.rootDirectory);
            page.source = newRoot / relative;
        }
        for (auto& component : copy.components) {
            const fs::path relative = fs::relative(component.source, data_.rootDirectory);
            component.source = newRoot / relative;
        }
        copy.projectFile = newProject;
        copy.rootDirectory = newRoot;
        if (!saveDocument(copy)) return false;
        data_ = std::move(copy);
        return true;
    } catch (const std::exception& e) { addError(e.what(), newProject); return false; }
}

bool UIDocument::saveDocument(const DocumentData& document) {
    errors_.clear();
    Json project = {{"format", "tuneui"}, {"version", document.formatVersion}, {"name", document.name},
                    {"designSize", document.designSize}, {"settings", document.settings},
                    {"startupPage", document.startupPage}, {"resources", Json::object()},
                    {"components", Json::array()}, {"pages", Json::array()}};
    for (const auto& r : document.resources) project["resources"][r.id] = {{"type", r.type}, {"path", r.path.generic_string()}};
    for (const auto& c : document.components) project["components"].push_back({{"id", c.id}, {"source", fs::relative(c.source, document.rootDirectory).generic_string()}, {"parameters", c.parameters}});
    for (const auto& p : document.pages) project["pages"].push_back({{"id", p.id}, {"source", fs::relative(p.source, document.rootDirectory).generic_string()}});
    try {
        fs::create_directories(document.rootDirectory);
        for (const auto& page : document.pages) {
            Json pageJson = {{"id", page.id}, {"background", page.background}, {"layers", Json::array()}};
            for (const auto& layer : page.layers) {
                Json layerJson = {{"id", layer.id}, {"zIndex", layer.zIndex}, {"clip", layer.clip}, {"layout", layer.layout}, {"children", Json::array()}};
                for (const auto& node : layer.children) layerJson["children"].push_back(serializeNode(node));
                pageJson["layers"].push_back(std::move(layerJson));
            }
            fs::create_directories(page.source.parent_path());
            std::ofstream pageOut(page.source, std::ios::binary | std::ios::trunc);
            if (!pageOut) { addError("Unable to write page file", page.source); return false; }
            pageOut << pageJson.dump(2) << '\n';
        }
        std::ofstream out(document.projectFile, std::ios::binary | std::ios::trunc);
        if (!out) { addError("Unable to write project file", document.projectFile); return false; }
        out << project.dump(2) << '\n';
    } catch (const std::exception& e) { addError(e.what(), document.projectFile); return false; }
    return true;
}

const NodeData* UIDocument::findNodeIn(const NodeData& node, const NodeId& id) const {
    if (node.id == id) return &node;
    for (const auto& child : node.children) if (auto* found = findNodeIn(child, id)) return found;
    return nullptr;
}
NodeData* UIDocument::findNodeIn(NodeData& node, const NodeId& id) const {
    if (node.id == id) return &node;
    for (auto& child : node.children) if (auto* found = findNodeIn(child, id)) return found;
    return nullptr;
}
const NodeData* UIDocument::findNode(const NodeId& id) const {
    for (const auto& page : data_.pages) for (const auto& layer : page.layers) for (const auto& node : layer.children)
        if (auto* found = findNodeIn(node, id)) return found;
    return nullptr;
}
NodeData* UIDocument::findNode(const NodeId& id) {
    for (auto& page : data_.pages) for (auto& layer : page.layers) for (auto& node : layer.children)
        if (auto* found = findNodeIn(node, id)) return found;
    return nullptr;
}
const PageData* UIDocument::findPage(const std::string& id) const {
    for (const auto& page : data_.pages) if (page.id == id) return &page;
    return nullptr;
}
void UIDocument::beginChange() {
    // Keep all edits until the consumer explicitly drains the change set.
    // Several document mutations can happen before the next application frame.
    lastChangeSet_.revision = ++revision_;
}

ChangeSet UIDocument::takeChangeSet() {
    ChangeSet result = std::move(lastChangeSet_);
    lastChangeSet_ = {};
    lastChangeSet_.revision = revision_;
    return result;
}
bool UIDocument::clearChangeSet(std::uint64_t expectedRevision) {
    if (lastChangeSet_.revision != expectedRevision) return false;
    lastChangeSet_.changes.clear();
    return true;
}
bool UIDocument::setProperty(const NodeId& id, const std::string& name, Json value) {
    if (name.empty()) return false;
    auto* node = findNode(id); if (!node) return false;
    if (node->properties.contains(name) && node->properties[name] == value) return true;
    beginChange(); node->properties[name] = value;
    lastChangeSet_.changes.push_back({ChangeSet::Kind::PropertyChanged, id, name, std::move(value)}); return true;
}
bool UIDocument::removeProperty(const NodeId& id, const std::string& name) {
    if (name.empty()) return false;
    auto* node = findNode(id);
    if (!node) return false;

    const auto it = node->properties.find(name);
    if (it == node->properties.end()) return false;

    beginChange();
    node->properties.erase(it);
    lastChangeSet_.changes.push_back({ChangeSet::Kind::PropertyRemoved, id, name, Json()});
    return true;
}

bool UIDocument::setLayout(const NodeId& id, Json layout) {
    if (!layout.is_object()) return false;
    auto* node = findNode(id); if (!node) return false;
    if (node->layout == layout) return true;
    beginChange(); node->layout = std::move(layout);
    lastChangeSet_.changes.push_back({ChangeSet::Kind::LayoutChanged, id, "layout", node->layout}); return true;
}
bool UIDocument::insertNode(const std::string& pageId, const std::string& layerId, const NodeId& parentId, NodeData node) {
    if (node.id.empty() || node.type.empty() || findNode(node.id)) return false;
    PageData* page = nullptr; for (auto& p : data_.pages) if (p.id == pageId) page = &p;
    if (!page) return false;
    LayerData* layer = nullptr; for (auto& l : page->layers) if (l.id == layerId) layer = &l;
    if (!layer) return false;
    std::vector<NodeId> ids;
    auto collect = [&](auto&& self, const NodeData& n) -> bool { if (findNode(n.id) || std::find(ids.begin(), ids.end(), n.id) != ids.end()) return false; ids.push_back(n.id); for (const auto& c : n.children) if (!self(self,c)) return false; return true; };
    if (!collect(collect, node)) return false;
    NodeData* parent = nullptr;
    if (!parentId.empty()) {
        auto findInPage = [&](auto&& self, NodeData& current) -> NodeData* {
            if (current.id == parentId) return &current;
            for (auto& child : current.children) if (auto* found = self(self, child)) return found;
            return nullptr;
        };
        for (auto& root : layer->children) if (auto* found = findInPage(findInPage, root)) { parent = found; break; }
        if (!parent) return false;
    }
    beginChange();
    if (parent) parent->children.push_back(std::move(node)); else layer->children.push_back(std::move(node));
    const NodeId insertedId = parent ? parent->children.back().id : layer->children.back().id;
    lastChangeSet_.changes.push_back({ChangeSet::Kind::NodeInserted, insertedId, {}, Json::object()}); return true;
}
bool UIDocument::removeNode(const NodeId& id) {
    for (auto& page : data_.pages) {
        for (auto& layer : page.layers) {
            MutableNodeLocation location;
            if (!findMutableNode(layer.children, id, location)) continue;
            location.siblings->erase(location.siblings->begin() + static_cast<std::ptrdiff_t>(location.index));
            beginChange();
            lastChangeSet_.changes.push_back({ChangeSet::Kind::NodeRemoved, id, {}, Json::object()});
            return true;
        }
    }
    return false;
}

bool UIDocument::setNodeType(const NodeId& id, std::string type) {
    if (type.empty()) return false;
    NodeData* node = findNode(id);
    if (!node) return false;
    if (node->type == type) return true;
    beginChange();
    node->type = std::move(type);
    lastChangeSet_.changes.push_back({ChangeSet::Kind::NodeTypeChanged, id, "type", node->type});
    return true;
}

bool UIDocument::moveNode(
    const NodeId& id,
    const std::string& targetPageId,
    const std::string& targetLayerId,
    const NodeId& targetParentId,
    std::size_t index) {
    if (id.empty() || targetPageId.empty() || targetLayerId.empty()) return false;

    MutableNodeLocation source;
    for (PageData& page : data_.pages) {
        for (LayerData& layer : page.layers) {
            if (findMutableNode(layer.children, id, source)) break;
        }
        if (source.node) break;
    }
    if (!source.node || !source.siblings) return false;

    PageData* targetPage = nullptr;
    for (PageData& page : data_.pages) {
        if (page.id == targetPageId) {
            targetPage = &page;
            break;
        }
    }
    if (!targetPage) return false;

    const bool targetLayerExists = std::any_of(targetPage->layers.begin(), targetPage->layers.end(),
        [&](const LayerData& layer) { return layer.id == targetLayerId; });
    if (!targetLayerExists) return false;
    if (!targetParentId.empty() && subtreeContains(*source.node, targetParentId)) return false;

    std::vector<NodeData>* targetContainer = findLayerNodeContainer(*targetPage, targetLayerId, targetParentId);
    if (!targetContainer) return false;

    const bool sameContainer = source.siblings == targetContainer;
    const std::size_t targetSizeAfterDetach = targetContainer->size() - (sameContainer ? 1u : 0u);
    const std::size_t resolvedIndex = index == static_cast<std::size_t>(-1) ?
        targetSizeAfterDetach : index;
    if (resolvedIndex > targetSizeAfterDetach) return false;

    NodeData moving = std::move(*source.node);
    source.siblings->erase(source.siblings->begin() + static_cast<std::ptrdiff_t>(source.index));

    // Reacquire because erasing a sibling can move the parent NodeData object.
    targetPage = nullptr;
    for (PageData& page : data_.pages) if (page.id == targetPageId) { targetPage = &page; break; }
    if (!targetPage) return false;
    targetContainer = findLayerNodeContainer(*targetPage, targetLayerId, targetParentId);
    if (!targetContainer) return false;
    const std::size_t finalIndex = std::min(resolvedIndex, targetContainer->size());
    targetContainer->insert(
        targetContainer->begin() + static_cast<std::ptrdiff_t>(finalIndex), std::move(moving));

    beginChange();
    lastChangeSet_.changes.push_back({
        ChangeSet::Kind::NodeMoved,
        id,
        "location",
        Json{{"pageId", targetPageId}, {"layerId", targetLayerId},
             {"parentId", targetParentId}, {"index", finalIndex}}});
    return true;
}

bool UIDocument::insertLayer(const std::string& pageId, LayerData layer, std::size_t index) {
    if (layer.id.empty() || !layer.layout.is_object()) return false;
    PageData* page = nullptr;
    for (PageData& item : data_.pages) if (item.id == pageId) { page = &item; break; }
    if (!page) return false;
    if (std::any_of(page->layers.begin(), page->layers.end(),
        [&](const LayerData& item) { return item.id == layer.id; })) return false;

    std::set<NodeId> existingIds;
    for (const PageData& itemPage : data_.pages) {
        for (const LayerData& itemLayer : itemPage.layers) {
            for (const NodeData& node : itemLayer.children) {
                const auto collectExisting = [&](auto&& self, const NodeData& current) -> void {
                    existingIds.insert(current.id);
                    for (const NodeData& child : current.children) self(self, child);
                };
                collectExisting(collectExisting, node);
            }
        }
    }
    std::set<NodeId> insertedIds;
    for (const NodeData& node : layer.children) {
        if (!collectUniqueNodeIds(node, insertedIds, existingIds)) return false;
    }

    const std::size_t resolvedIndex = index == static_cast<std::size_t>(-1) ? page->layers.size() : index;
    if (resolvedIndex > page->layers.size()) return false;
    const std::string layerId = layer.id;
    page->layers.insert(page->layers.begin() + static_cast<std::ptrdiff_t>(resolvedIndex), std::move(layer));
    beginChange();
    lastChangeSet_.changes.push_back({
        ChangeSet::Kind::LayerInserted, layerId, "index", Json(resolvedIndex)});
    return true;
}

bool UIDocument::removeLayer(const std::string& pageId, const std::string& layerId) {
    PageData* page = nullptr;
    for (PageData& item : data_.pages) if (item.id == pageId) { page = &item; break; }
    if (!page) return false;
    const auto it = std::find_if(page->layers.begin(), page->layers.end(),
        [&](const LayerData& item) { return item.id == layerId; });
    if (it == page->layers.end()) return false;
    page->layers.erase(it);
    beginChange();
    lastChangeSet_.changes.push_back({ChangeSet::Kind::LayerRemoved, layerId, {}, Json::object()});
    return true;
}

bool UIDocument::moveLayer(const std::string& pageId, const std::string& layerId, std::size_t index) {
    PageData* page = nullptr;
    for (PageData& item : data_.pages) if (item.id == pageId) { page = &item; break; }
    if (!page) return false;
    const auto it = std::find_if(page->layers.begin(), page->layers.end(),
        [&](const LayerData& item) { return item.id == layerId; });
    if (it == page->layers.end()) return false;
    const std::size_t oldIndex = static_cast<std::size_t>(std::distance(page->layers.begin(), it));
    const std::size_t finalSize = page->layers.size() - 1;
    if (index > finalSize) return false;
    if (oldIndex == index) return true;
    LayerData moving = std::move(*it);
    page->layers.erase(page->layers.begin() + static_cast<std::ptrdiff_t>(oldIndex));
    page->layers.insert(page->layers.begin() + static_cast<std::ptrdiff_t>(index), std::move(moving));
    beginChange();
    lastChangeSet_.changes.push_back({ChangeSet::Kind::LayerMoved, layerId, "index", Json(index)});
    return true;
}

bool UIDocument::setLayerZIndex(const std::string& pageId, const std::string& layerId, int zIndex) {
    PageData* page = nullptr;
    for (PageData& item : data_.pages) if (item.id == pageId) { page = &item; break; }
    if (!page) return false;
    for (LayerData& layer : page->layers) {
        if (layer.id != layerId) continue;
        if (layer.zIndex == zIndex) return true;
        layer.zIndex = zIndex;
        beginChange();
        lastChangeSet_.changes.push_back({ChangeSet::Kind::LayerChanged, layerId, "zIndex", Json(zIndex)});
        return true;
    }
    return false;
}

bool UIDocument::setLayerClip(const std::string& pageId, const std::string& layerId, bool clip) {
    PageData* page = nullptr;
    for (PageData& item : data_.pages) if (item.id == pageId) { page = &item; break; }
    if (!page) return false;
    for (LayerData& layer : page->layers) {
        if (layer.id != layerId) continue;
        if (layer.clip == clip) return true;
        layer.clip = clip;
        beginChange();
        lastChangeSet_.changes.push_back({ChangeSet::Kind::LayerChanged, layerId, "clip", Json(clip)});
        return true;
    }
    return false;
}

bool UIDocument::setLayerLayout(const std::string& pageId, const std::string& layerId, Json layout) {
    if (!layout.is_object()) return false;
    PageData* page = nullptr;
    for (PageData& item : data_.pages) if (item.id == pageId) { page = &item; break; }
    if (!page) return false;
    for (LayerData& layer : page->layers) {
        if (layer.id != layerId) continue;
        if (layer.layout == layout) return true;
        layer.layout = std::move(layout);
        beginChange();
        lastChangeSet_.changes.push_back({ChangeSet::Kind::LayerChanged, layerId, "layout", layer.layout});
        return true;
    }
    return false;
}

} // namespace tuneui
