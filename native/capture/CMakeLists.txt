find_package(Qt6 REQUIRED COMPONENTS Multimedia Concurrent)

add_library(deck-capture STATIC)
target_sources(
    deck-capture
    PRIVATE
    capturebackend.hpp
    capturebackend.cpp
    captureboundary.hpp
    captureboundary.cpp
    captureservice.hpp
    captureservice.cpp
    capturestream.hpp
    capturestream.cpp
)
target_include_directories(deck-capture PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(
    deck-capture
    PUBLIC Qt6::Core Qt6::Gui Qt6::Multimedia Qt6::Concurrent deck-core
)
if(WIN32)
    target_link_libraries(deck-capture PUBLIC deck-platform-windows)
endif()
if(MSVC)
    target_compile_options(deck-capture PRIVATE /W4 /permissive- /bigobj)
    target_compile_definitions(deck-capture PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
