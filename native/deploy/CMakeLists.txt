if(NOT TARGET playtest-deck)
    message(FATAL_ERROR "Deploy targets require the playtest-deck application target")
endif()

set(DECK_PACKAGE_SCRIPT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_custom_target(
    development-assets
    ALL
    COMMAND
        "${CMAKE_COMMAND}"
        "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
        "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
        -P
        "${DECK_PACKAGE_SCRIPT_DIR}/stage-development-assets.cmake"
    COMMENT "Staging development worker assets into the build tree"
    VERBATIM
)
add_dependencies(playtest-deck development-assets)

add_custom_target(
    setup-development-runtime
    COMMAND
        "${CMAKE_COMMAND}"
        "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
        "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
        -P
        "${DECK_PACKAGE_SCRIPT_DIR}/setup-development-runtime.cmake"
    COMMENT "Bootstrapping the development worker runtime (explicit, network-capable)"
    VERBATIM
)
add_dependencies(setup-development-runtime development-assets)
if(WIN32)
    find_program(DECK_POWERSHELL NAMES pwsh powershell)
    if(DECK_POWERSHELL)
        add_custom_target(
            package-windows
            COMMAND
                "${DECK_POWERSHELL}"
                -NoProfile
                -ExecutionPolicy
                Bypass
                -File
                "${DECK_PACKAGE_SCRIPT_DIR}/package-windows.ps1"
                -BuildDir
                "${CMAKE_BINARY_DIR}/native"
                -SourceDir
                "${CMAKE_SOURCE_DIR}"
                -Destination
                "${CMAKE_BINARY_DIR}/package/windows"
                -Version
                "${PROJECT_VERSION}"
            COMMENT "Staging the portable/per-user Windows package"
            VERBATIM
        )
        add_dependencies(package-windows playtest-deck playtest-deck-cli)
        if(TARGET playtest-deck-launcher)
            add_dependencies(package-windows playtest-deck-launcher)
        endif()
        if(TARGET package-windows)
            add_custom_target(
                installer-windows
                COMMAND
                    "${DECK_POWERSHELL}"
                    -NoProfile
                    -ExecutionPolicy
                    Bypass
                    -File
                    "${DECK_PACKAGE_SCRIPT_DIR}/build-windows-msi.ps1"
                    -BuildDir
                    "${CMAKE_BINARY_DIR}/native"
                    -SourceDir
                    "${CMAKE_SOURCE_DIR}"
                    -PackageDir
                    "${CMAKE_BINARY_DIR}/package/windows"
                    -DestinationDir
                    "${CMAKE_BINARY_DIR}"
                    -Version
                    "${PROJECT_VERSION}"
                    -SkipPackage
                COMMENT "Building the per-user Windows MSI installer"
                VERBATIM
            )
            add_dependencies(installer-windows package-windows)
        endif()
    endif()
else()
    string(TIMESTAMP DECK_RELEASE_DATE "%Y-%m-%d" UTC)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/flatpak/io.github.MrHands.PlaytestDeck.metainfo.xml.in"
        "${CMAKE_BINARY_DIR}/native/io.github.MrHands.PlaytestDeck.metainfo.xml"
        @ONLY
    )
    find_program(DECK_BASH NAMES bash)
    if(DECK_BASH)
        add_custom_target(
            package-linux
            COMMAND
                "${DECK_BASH}"
                "${DECK_PACKAGE_SCRIPT_DIR}/package-linux.sh"
                "${CMAKE_BINARY_DIR}/native"
                "${CMAKE_SOURCE_DIR}"
                "${CMAKE_BINARY_DIR}/package/linux/PlaytestDeck.AppDir"
                "${PROJECT_VERSION}"
            COMMENT "Staging the Linux AppDir bundle (clean-account G3 check remains pending)"
            VERBATIM
        )
        add_dependencies(package-linux playtest-deck playtest-deck-cli)
        find_program(DECK_FLATPAK_BUILDER NAMES flatpak-builder)
        if(DECK_FLATPAK_BUILDER)
            add_custom_target(
                package-flatpak
                COMMAND
                    "${DECK_BASH}"
                    "${DECK_PACKAGE_SCRIPT_DIR}/build-flatpak.sh"
                    "${CMAKE_BINARY_DIR}/package/flatpak"
                    "${PROJECT_VERSION}"
                COMMENT "Building the Linux Flatpak bundle"
                VERBATIM
            )
            add_dependencies(package-flatpak playtest-deck playtest-deck-cli)
        endif()
    endif()
endif()
