# One end-to-end example: load a real TuneUI JSON project, build its runtime
# widget tree, and render it through the public Window/Renderer APIs.

add_executable(tuneui_demo demo/main.cpp)
target_link_libraries(tuneui_demo PRIVATE TuneUI)
target_compile_definitions(tuneui_demo PRIVATE
    TUNEUI_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

if (MSVC)
    target_compile_options(tuneui_demo PRIVATE /W4)
else ()
    target_compile_options(tuneui_demo PRIVATE -Wall -Wextra -Wpedantic)
endif ()

if (TUNEUI_BUILD_TESTS AND BUILD_TESTING)
    add_test(NAME tuneui_demo_smoke COMMAND tuneui_demo --frames 3)
    set_tests_properties(tuneui_demo_smoke PROPERTIES
        LABELS requires-display
        TIMEOUT 60
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    )
endif ()
