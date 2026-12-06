# GoogleTest is provided by FetchContent in the top-level CMakeLists.txt.
# Keep test files grouped by subsystem so coverage can grow without turning
# unit_tests.cpp into an unmaintainable monolithic test source.

add_executable(tuneui_unit_tests
    unit_tests.cpp
    property_tests.cpp
    layout_tests.cpp
    widget_tree_tests.cpp
    input_dispatcher_tests.cpp
    runtime_reconciler_tests.cpp
    json_file_watcher_tests.cpp
)

target_link_libraries(tuneui_unit_tests PRIVATE TuneUI GTest::gtest_main)

target_compile_features(tuneui_unit_tests PRIVATE cxx_std_23)

if (MSVC)
    target_compile_options(tuneui_unit_tests PRIVATE /W4)
else ()
    target_compile_options(tuneui_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
endif ()

# One CTest entry per TEST(), with gtest's --gtest_filter support.
include(GoogleTest)
gtest_discover_tests(tuneui_unit_tests
    PROPERTIES LABELS unit
)
