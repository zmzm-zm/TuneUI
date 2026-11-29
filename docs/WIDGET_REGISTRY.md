# Widget Registry and Factory

The registry describes which C++ widget types may be instantiated by a JSON document.
`WidgetFactory` reads a `UIDocument` page and creates a separate runtime `Widget` tree;
it does not modify the document model.

## Built-in registrations

```cpp
tuneui::WidgetRegistry registry;
tuneui::registerBuiltinWidgets(registry); // Panel, Label, Button

tuneui::WidgetFactory factory(registry);
auto runtime = factory.create(document, "main");
if (!runtime.valid()) {
    for (const auto& error : runtime.errors()) std::cerr << error << '\\n';
}
```

## Custom widget types

```cpp
tuneui::WidgetDescriptor descriptor;
descriptor.type = "Gauge";
descriptor.properties.push_back({
    "value", tuneui::DescriptorValueType::Number, 0.0, true,
    true, false, true
});
descriptor.creator = [](const std::string& key) {
    return std::make_unique<MyGauge>(key);
};
if (!registry.registerWidget(std::move(descriptor))) {
    // Empty type, missing creator, duplicate property or duplicate type.
}
```

Unknown widget types, unknown properties, and property values with the wrong JSON type
are reported as factory errors. A failed page build returns no root tree; the source
`UIDocument` remains unchanged. Current built-in widgets are runtime model nodes; their
specialized visual drawing implementations are a later rendering milestone.

## Unit tests

The registry/factory behavior is covered in `tests/unit_tests.cpp`:

- built-in descriptor lookup and property metadata;
- invalid and duplicate registration, unregister behavior, sorted type listing;
- runtime tree construction, property conversion, and descriptor defaults;
- unknown widget type, unknown property, and mismatched property value errors;
- missing page handling.

Run these with the normal CMake test configuration (`TUNEUI_BUILD_TESTS=ON`) and `ctest --output-on-failure`.
