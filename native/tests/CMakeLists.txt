find_package(Qt6 REQUIRED COMPONENTS Test)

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
add_test(NAME probe-synthetic COMMAND playtest-deck-probe --smoke-test)
set_tests_properties(probe-synthetic PROPERTIES TIMEOUT 20)
