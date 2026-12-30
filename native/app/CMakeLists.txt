find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_library(deck-startup STATIC)
target_sources(
    deck-startup
    PRIVATE
    startupmanager.hpp
    startupmanager.cpp
)
target_include_directories(deck-startup PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-startup PUBLIC Qt6::Core)

qt_add_executable(playtest-deck)
target_sources(
    playtest-deck
    PRIVATE
    main.cpp
)
target_include_directories(playtest-deck PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(
    playtest-deck
    PRIVATE deck-core deck-capture deck-audio deck-ipc deck-cli deck-startup deck-ui
    Qt6::Widgets Qt6::Network
)
set_target_properties(
    playtest-deck
    PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
        WIN32_EXECUTABLE TRUE
)
target_compile_definitions(playtest-deck PRIVATE DECK_PRODUCT_VERSION="${PROJECT_VERSION}")
if(MSVC)
    target_compile_options(playtest-deck PRIVATE /W4 /permissive- /bigobj)
    target_compile_definitions(playtest-deck PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    if(TARGET Qt6::windeployqt)
        add_custom_command(
            TARGET playtest-deck
            POST_BUILD
            COMMAND
                "$<TARGET_FILE:Qt6::windeployqt>"
                --no-translations
                "$<IF:$<CONFIG:Debug>,--debug,--release>"
                --include-plugins
                qoffscreen
                "$<TARGET_FILE:playtest-deck>"
            COMMENT "Deploying Qt runtime next to playtest-deck"
            VERBATIM
        )
    endif()
endif()
