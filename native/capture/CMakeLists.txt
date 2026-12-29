find_package(Qt6 REQUIRED COMPONENTS Multimedia Concurrent)

add_library(deck-capture STATIC)
target_sources(
    deck-capture
    PRIVATE
    capturestream.hpp
    capturestream.cpp
)
target_include_directories(deck-capture PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(
    deck-capture
    PUBLIC Qt6::Core Qt6::Gui Qt6::Multimedia Qt6::Concurrent
    PRIVATE deck-test-support
)
if(WIN32)
    target_link_libraries(deck-capture PUBLIC deck-platform-windows)
endif()
if(MSVC)
    target_compile_options(deck-capture PRIVATE /W4 /permissive- /bigobj)
endif()
