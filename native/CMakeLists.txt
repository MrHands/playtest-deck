add_library(deck-core STATIC capture/framebuffer.cpp capture/frozenframe.hpp capture/pattern.cpp)
target_include_directories(deck-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-core PUBLIC Qt6::Core Qt6::Gui)

qt_add_executable(
	playtest-deck-probe
	ui/main.cpp
	ui/probe.cpp
	ui/probe.hpp
	ui/patternwindow.cpp
	ui/patternwindow.hpp
	ui/probesource.hpp
	ui/desktopverification.cpp
	ui/desktopverification.hpp
	capture/capturestream.cpp
	capture/capturestream.hpp
)
target_link_libraries(playtest-deck-probe PRIVATE deck-core Qt6::Widgets Qt6::Multimedia Qt6::Concurrent)
if(MSVC)
    target_compile_options(playtest-deck-probe PRIVATE /W4 /permissive- /bigobj)
endif()
if(WIN32)
    target_sources(
        playtest-deck-probe
        PRIVATE
        platform/windowscapture.cpp
        platform/windowscapture.hpp
        platform/windowscaptureworker.cpp
        platform/windowscaptureworker.hpp
    )
    target_link_libraries(playtest-deck-probe PRIVATE d3d11 dxgi windowsapp dwmapi)
    target_compile_definitions(playtest-deck-probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(BUILD_TESTING)
    qt_add_executable(capture-tests tests/capturetest.cpp tests/capturetest.hpp)
    target_link_libraries(capture-tests PRIVATE deck-core Qt6::Test)
    add_test(NAME capture-core COMMAND capture-tests)
    add_test(NAME probe-synthetic COMMAND playtest-deck-probe --smoke-test)
    set_tests_properties(probe-synthetic PROPERTIES TIMEOUT 20)
endif()
