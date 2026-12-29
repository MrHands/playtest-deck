add_library(deck-test-support STATIC)
target_sources(
    deck-test-support
    PRIVATE
    pattern.hpp
    pattern.cpp
    fakecapturebackend.hpp
    fakecapturebackend.cpp
)
target_include_directories(deck-test-support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-test-support PUBLIC Qt6::Core Qt6::Gui deck-capture)
if(MSVC)
    target_compile_options(deck-test-support PRIVATE /W4 /permissive- /bigobj)
endif()
