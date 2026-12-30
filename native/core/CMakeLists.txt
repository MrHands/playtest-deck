find_package(Qt6 REQUIRED COMPONENTS Concurrent)

add_library(deck-core STATIC)
target_sources(
    deck-core
    PRIVATE
    framebuffer.hpp
    framebuffer.cpp
    frozenframe.hpp
    command.hpp
    command.cpp
    observation.hpp
    observation.cpp
    pendingjob.hpp
    pendingjob.cpp
    bugdraft.hpp
    bugdraft.cpp
    sessionstate.hpp
    sessionstate.cpp
    sessioncontroller.hpp
    sessioncontroller.cpp
    transcriptionqueue.hpp
    transcriptionqueue.cpp
    stroke.hpp
    stroke.cpp
    strokerenderer.hpp
    strokerenderer.cpp
    speechruntime.hpp
    speechruntime.cpp
)
target_include_directories(deck-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-core PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent)
if(MSVC)
    target_compile_options(deck-core PRIVATE /W4 /permissive- /bigobj)
endif()
