find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Concurrent)

qt_add_executable(playtest-deck-probe)
target_sources(
    playtest-deck-probe
    PRIVATE
    main.cpp
    probe.hpp
    probe.cpp
    patternwindow.hpp
    patternwindow.cpp
    probesource.hpp
    desktopverification.hpp
    desktopverification.cpp
)
target_include_directories(playtest-deck-probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(playtest-deck-probe PRIVATE deck-capture deck-core deck-test-support Qt6::Widgets)
set_target_properties(
    playtest-deck-probe
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(playtest-deck-probe PRIVATE /W4 /permissive- /bigobj)
endif()
if(WIN32)
    target_compile_definitions(playtest-deck-probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
