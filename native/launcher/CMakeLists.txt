qt_add_executable(playtest-deck-launcher)
target_sources(playtest-deck-launcher PRIVATE main.cpp)
target_link_libraries(playtest-deck-launcher PRIVATE deck-cli deck-ipc Qt6::Core)
set_target_properties(
    playtest-deck-launcher
    PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
        WIN32_EXECUTABLE TRUE
)
if(MSVC)
    target_compile_options(playtest-deck-launcher PRIVATE /W4 /permissive- /bigobj)
endif()
