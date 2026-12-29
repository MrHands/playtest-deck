find_package(Qt6 REQUIRED COMPONENTS Network Gui)

add_library(deck-ipc STATIC)
target_sources(
    deck-ipc
    PRIVATE
    localcommandclient.hpp
    localcommandclient.cpp
    localcommandserver.hpp
    localcommandserver.cpp
    shortcutmanager.hpp
    shortcutmanager.cpp
)
target_include_directories(deck-ipc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-ipc PUBLIC Qt6::Core Qt6::Network Qt6::Gui)
if(MSVC)
    target_compile_options(deck-ipc PRIVATE /W4 /permissive- /bigobj)
endif()
