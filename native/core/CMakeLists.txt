add_library(deck-core STATIC)
target_sources(
    deck-core
    PRIVATE
    framebuffer.hpp
    framebuffer.cpp
    frozenframe.hpp
)
target_include_directories(deck-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-core PUBLIC Qt6::Core Qt6::Gui)
if(MSVC)
    target_compile_options(deck-core PRIVATE /W4 /permissive- /bigobj)
endif()
