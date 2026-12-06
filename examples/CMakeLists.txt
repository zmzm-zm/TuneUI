# One end-to-end example using the high-level Application API.
add_executable(tuneui_demo demo/main.cpp)
target_link_libraries(tuneui_demo PRIVATE TuneUI)
target_compile_options(tuneui_demo PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(tuneui_demo PRIVATE
        TUNEUI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/demo"
)

if(TUNEUI_BUILD_TESTS AND BUILD_TESTING)
    add_test(NAME tuneui_demo_smoke COMMAND tuneui_demo --frames 3)
    set_tests_properties(tuneui_demo_smoke PROPERTIES
        LABELS requires-display
        TIMEOUT 60
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/demo"
    )
endif()
