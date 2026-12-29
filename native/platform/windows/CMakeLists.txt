add_library(deck-platform-windows STATIC)
target_sources(
    deck-platform-windows
    PRIVATE
    windowscapture.hpp
    windowscapture.cpp
    windowscaptureworker.hpp
    windowscaptureworker.cpp
)
target_include_directories(deck-platform-windows PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-platform-windows PUBLIC Qt6::Core Qt6::Gui PRIVATE d3d11 dxgi windowsapp dwmapi)
target_compile_definitions(deck-platform-windows PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
    target_compile_options(deck-platform-windows PRIVATE /W4 /permissive- /bigobj)
endif()
