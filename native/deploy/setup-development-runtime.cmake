if(NOT DEFINED SOURCE_DIR OR NOT DEFINED BUILD_DIR)
    message(FATAL_ERROR "setup-development-runtime.cmake requires SOURCE_DIR and BUILD_DIR")
endif()

file(TO_CMAKE_PATH "${SOURCE_DIR}" source_dir)
file(TO_CMAKE_PATH "${BUILD_DIR}" build_dir)
set(runtime_dir "${build_dir}/worker-runtime")
set(venv_dir "${source_dir}/worker/.venv")

set(runtime_complete FALSE)
if(EXISTS "${runtime_dir}/runtime.json" AND EXISTS "${runtime_dir}/worker.py")
    if(CMAKE_HOST_WIN32)
        if(EXISTS "${runtime_dir}/python.exe" OR EXISTS "${runtime_dir}/Scripts/python.exe")
            set(runtime_complete TRUE)
        endif()
    else()
        if(EXISTS "${runtime_dir}/bin/python" OR EXISTS "${runtime_dir}/bin/python3")
            set(runtime_complete TRUE)
        endif()
    endif()
endif()

set(venv_complete FALSE)
if(CMAKE_HOST_WIN32)
    if(EXISTS "${venv_dir}/Scripts/python.exe")
        set(venv_complete TRUE)
    endif()
else()
    if(EXISTS "${venv_dir}/bin/python")
        set(venv_complete TRUE)
    endif()
endif()

if(runtime_complete)
    message(STATUS "Private development worker runtime already exists at ${runtime_dir}; nothing to do.")
elseif(venv_complete)
    message(STATUS "Development worker virtual environment already exists at ${venv_dir}; nothing to do.")
else()
    if(CMAKE_HOST_WIN32)
        find_program(DECK_SETUP_POWERSHELL NAMES pwsh powershell)
        if(NOT DECK_SETUP_POWERSHELL)
            message(FATAL_ERROR "PowerShell is required to stage the private development worker runtime.")
        endif()
        find_program(DECK_SETUP_HOST_PYTHON NAMES python python3)
        if(NOT DECK_SETUP_HOST_PYTHON)
            message(FATAL_ERROR "Host Python is required to stage the private development worker runtime. Add Python 3.12 to PATH and rerun this target.")
        endif()
        execute_process(
            COMMAND
                "${DECK_SETUP_POWERSHELL}"
                -NoProfile
                -ExecutionPolicy
                Bypass
                -File
                "${source_dir}/native/deploy/stage-worker-runtime.ps1"
                -Destination
                "${runtime_dir}"
                -SourceDir
                "${source_dir}"
                -HostPython
                "${DECK_SETUP_HOST_PYTHON}"
            RESULT_VARIABLE setup_result
            OUTPUT_VARIABLE setup_output
            ERROR_VARIABLE setup_error
        )
        if(NOT setup_result EQUAL 0)
            message(FATAL_ERROR "Staging the private development worker runtime failed (${setup_result}):\n${setup_output}\n${setup_error}")
        endif()
        message(STATUS "${setup_output}")
    else()
        find_program(DECK_SETUP_BASH NAMES bash sh)
        if(NOT DECK_SETUP_BASH)
            message(FATAL_ERROR "A POSIX shell is required to set up the development worker virtual environment.")
        endif()
        find_program(DECK_SETUP_PYTHON NAMES python3 python)
        if(NOT DECK_SETUP_PYTHON)
            message(FATAL_ERROR "Python is required to set up the development worker virtual environment.")
        endif()
        execute_process(
            COMMAND
                "${DECK_SETUP_BASH}"
                "${source_dir}/native/deploy/setup-worker.sh"
                "${DECK_SETUP_PYTHON}"
                "${venv_dir}"
            WORKING_DIRECTORY
                "${source_dir}"
            RESULT_VARIABLE setup_result
            OUTPUT_VARIABLE setup_output
            ERROR_VARIABLE setup_error
        )
        if(NOT setup_result EQUAL 0)
            message(FATAL_ERROR "Setting up the development worker virtual environment failed (${setup_result}):\n${setup_output}\n${setup_error}")
        endif()
        message(STATUS "${setup_output}")
    endif()
endif()
