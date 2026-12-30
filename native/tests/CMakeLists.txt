find_package(Qt6 REQUIRED COMPONENTS Test Widgets Network)

qt_add_executable(capture-tests)
target_sources(
    capture-tests
    PRIVATE
    capturetest.hpp
    capturetest.cpp
)
target_include_directories(capture-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(capture-tests PRIVATE deck-core deck-test-support Qt6::Test)
set_target_properties(
    capture-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(capture-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME capture-core COMMAND capture-tests)

qt_add_executable(session-tests)
target_sources(
    session-tests
    PRIVATE
    sessiontest.hpp
    sessiontest.cpp
)
target_include_directories(session-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(session-tests PRIVATE deck-core Qt6::Test)
set_target_properties(
    session-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(session-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME session-core COMMAND session-tests)

qt_add_executable(instance-tests)
target_sources(
    instance-tests
    PRIVATE
    instancetest.hpp
    instancetest.cpp
)
target_include_directories(instance-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(instance-tests PRIVATE deck-ui deck-ipc deck-core Qt6::Test)
add_dependencies(instance-tests playtest-deck-cli)
if(TARGET playtest-deck-launcher)
    add_dependencies(instance-tests playtest-deck-launcher)
endif()
set_target_properties(
    instance-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(instance-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME instance-core COMMAND instance-tests)

qt_add_executable(capture-boundary-tests)
target_sources(
    capture-boundary-tests
    PRIVATE
    captureboundarytest.hpp
    captureboundarytest.cpp
)
target_include_directories(capture-boundary-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(capture-boundary-tests PRIVATE deck-ui deck-capture deck-test-support deck-core Qt6::Test)
set_target_properties(
    capture-boundary-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(capture-boundary-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME capture-boundary COMMAND capture-boundary-tests)

qt_add_executable(audio-tests)
target_sources(
    audio-tests
    PRIVATE
    audiotest.hpp
    audiotest.cpp
)
target_include_directories(audio-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(audio-tests PRIVATE deck-audio deck-core Qt6::Test)
target_compile_definitions(audio-tests PRIVATE DECK_FAKEWORKER_PATH="${CMAKE_SOURCE_DIR}/native/testsupport/fakeworker.py")
set_target_properties(
    audio-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(audio-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME audio-core COMMAND audio-tests)

qt_add_executable(drawing-tests)
target_sources(
    drawing-tests
    PRIVATE
    drawingtest.hpp
    drawingtest.cpp
)
target_include_directories(drawing-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(drawing-tests PRIVATE deck-ui deck-capture deck-core deck-test-support Qt6::Test)
set_target_properties(
    drawing-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(drawing-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME drawing-core COMMAND drawing-tests)

qt_add_executable(bug-tests)
target_sources(
    bug-tests
    PRIVATE
    bugtest.hpp
    bugtest.cpp
)
target_include_directories(bug-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(bug-tests PRIVATE deck-ui deck-core Qt6::Test)
set_target_properties(
    bug-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(bug-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME bug-core COMMAND bug-tests)

qt_add_executable(cli-tests)
target_sources(
    cli-tests
    PRIVATE
    clitest.hpp
    clitest.cpp
)
target_include_directories(cli-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cli-tests PRIVATE deck-cli deck-ipc deck-core deck-startup Qt6::Test)
target_compile_definitions(
    cli-tests
    PRIVATE
    DECK_CLI_EXECUTABLE="${CMAKE_BINARY_DIR}/native/playtest-deck-cli${CMAKE_EXECUTABLE_SUFFIX}"
)
add_dependencies(cli-tests playtest-deck-cli)
if(TARGET playtest-deck-launcher)
    target_compile_definitions(
        cli-tests
        PRIVATE
        DECK_LAUNCHER_EXECUTABLE="${CMAKE_BINARY_DIR}/native/playtest-deck-launcher${CMAKE_EXECUTABLE_SUFFIX}"
    )
    add_dependencies(cli-tests playtest-deck-launcher)
endif()
set_target_properties(
    cli-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(cli-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME cli-core COMMAND cli-tests)

qt_add_executable(report-tests)
target_sources(
    report-tests
    PRIVATE
    reporttest.hpp
    reporttest.cpp
)
target_include_directories(report-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(report-tests PRIVATE deck-ui deck-core Qt6::Test)
target_compile_definitions(report-tests PRIVATE DECK_FIXTURES_PATH="${CMAKE_SOURCE_DIR}/native/testsupport/fixtures/sessions")
set_target_properties(
    report-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(report-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME report-core COMMAND report-tests)
add_test(
    NAME no-http-listener
    COMMAND
        ${CMAKE_COMMAND}
        -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
        -P
        ${CMAKE_CURRENT_SOURCE_DIR}/check-no-http.cmake
)

qt_add_executable(project-tests)
target_sources(
    project-tests
    PRIVATE
    projecttest.hpp
    projecttest.cpp
)
target_include_directories(project-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(project-tests PRIVATE deck-ui deck-core Qt6::Test)
target_compile_definitions(project-tests PRIVATE DECK_FAKEWORKER_PATH="${CMAKE_SOURCE_DIR}/native/testsupport/fakeworker.py")
set_target_properties(
    project-tests
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/native"
)
if(MSVC)
    target_compile_options(project-tests PRIVATE /W4 /permissive- /bigobj)
endif()
add_test(NAME project-ui COMMAND project-tests)
set_tests_properties(project-ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

if(TARGET playtest-deck-probe)
    add_test(NAME probe-synthetic COMMAND playtest-deck-probe --smoke-test)
    set_tests_properties(probe-synthetic PROPERTIES TIMEOUT 20)
endif()

if(WIN32)
    find_program(DECK_TEST_POWERSHELL NAMES pwsh powershell)
    if(DECK_TEST_POWERSHELL)
        add_test(
            NAME deploy-windows-scripts
            COMMAND
                "${DECK_TEST_POWERSHELL}"
                -NoProfile
                -ExecutionPolicy
                Bypass
                -File
                "${CMAKE_SOURCE_DIR}/native/deploy/test-package-windows.ps1"
        )
        set_tests_properties(deploy-windows-scripts PROPERTIES TIMEOUT 120)
    endif()
endif()
if(UNIX)
    find_program(DECK_TEST_BASH NAMES bash)
    if(DECK_TEST_BASH)
        add_test(
            NAME deploy-linux-scripts
            COMMAND
                "${DECK_TEST_BASH}"
                "${CMAKE_SOURCE_DIR}/native/deploy/test-package-linux.sh"
        )
        set_tests_properties(deploy-linux-scripts PROPERTIES TIMEOUT 120)
    endif()
endif()
