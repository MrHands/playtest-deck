if(EXISTS "${SOURCE_DIR}/web")
    message(FATAL_ERROR "Legacy web directory remains in the native-only tree")
endif()
if(EXISTS "${SOURCE_DIR}/package.json")
    message(FATAL_ERROR "Legacy package.json remains in the native-only tree")
endif()

file(GLOB_RECURSE legacy_playtest_files
    "${SOURCE_DIR}/playtest/*.mjs"
    "${SOURCE_DIR}/playtest/*.ps1"
    "${SOURCE_DIR}/playtest/*.py"
    "${SOURCE_DIR}/playtest/*.service"
    "${SOURCE_DIR}/playtest/*.json"
)
foreach(legacy_file IN LISTS legacy_playtest_files)
    if(NOT legacy_file MATCHES "/playtest/config\\.json$")
        message(FATAL_ERROR "Legacy playtest file remains: ${legacy_file}")
    endif()
endforeach()

file(GLOB_RECURSE native_sources
    "${SOURCE_DIR}/native/*.cpp"
    "${SOURCE_DIR}/native/*.hpp"
)
foreach(source IN LISTS native_sources)
    file(READ "${source}" content)
    foreach(forbidden "QTcpServer" "QHttpServer" "QHostAddress" "PLAYTEST_TOKEN" "Bearer ")
        string(FIND "${content}" "${forbidden}" found)
        if(NOT found EQUAL -1)
            message(FATAL_ERROR "Forbidden HTTP listener or token reference '${forbidden}' in ${source}")
        endif()
    endforeach()
endforeach()
