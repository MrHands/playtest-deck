add_library(deck-cli STATIC)
target_sources(
    deck-cli
    PRIVATE
    commandline.hpp
    commandline.cpp
    commandrouter.hpp
    commandrouter.cpp
    launchergenerator.hpp
    launchergenerator.cpp
)
target_include_directories(deck-cli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-cli PUBLIC deck-core deck-ipc Qt6::Core)
if(MSVC)
    target_compile_options(deck-cli PRIVATE /W4 /permissive- /bigobj)
endif()

qt_add_executable(playtest-deck-cli)
target_sources(playtest-deck-cli PRIVATE main.cpp)
target_link_libraries(playtest-deck-cli PRIVATE deck-cli Qt6::Core)
set_target_properties(
    playtest-deck-cli
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(playtest-deck-cli PRIVATE /W4 /permissive- /bigobj)
endif()
