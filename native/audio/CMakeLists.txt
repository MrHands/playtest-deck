find_package(Qt6 REQUIRED COMPONENTS Multimedia)

add_library(deck-audio STATIC)
target_sources(
    deck-audio
    PRIVATE
    audiorecorder.hpp
    audiorecorder.cpp
    workeradapter.hpp
    workeradapter.cpp
)
target_include_directories(deck-audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-audio PUBLIC deck-core Qt6::Core Qt6::Multimedia)
if(MSVC)
    target_compile_options(deck-audio PRIVATE /W4 /permissive- /bigobj)
endif()
