if(NOT DEFINED SOURCE_DIR OR NOT DEFINED BUILD_DIR)
    message(FATAL_ERROR "stage-development-assets.cmake requires SOURCE_DIR and BUILD_DIR")
endif()

file(TO_CMAKE_PATH "${SOURCE_DIR}" source_dir)
file(TO_CMAKE_PATH "${BUILD_DIR}" build_dir)
set(share_dir "${build_dir}/share/playtest-deck")
set(fixture_dir "${share_dir}/fixtures/speech")
file(MAKE_DIRECTORY "${share_dir}" "${fixture_dir}")

function(copy_asset source destination label)
    if(NOT EXISTS "${source}")
        message(FATAL_ERROR "Missing development asset (${label}): ${source}")
    endif()
    file(COPY_FILE "${source}" "${destination}" ONLY_IF_DIFFERENT)
endfunction()

copy_asset(
    "${source_dir}/worker/worker.py"
    "${share_dir}/worker.py"
    "worker script"
)
copy_asset(
    "${source_dir}/native/deploy/model-manifest.json"
    "${share_dir}/model-manifest.json"
    "model manifest"
)
copy_asset(
    "${source_dir}/native/testsupport/fixtures/speech/transcription-check.wav"
    "${fixture_dir}/transcription-check.wav"
    "speech fixture"
)

function(json_escape output value)
    string(REPLACE "\\" "\\\\" escaped "${value}")
    string(REPLACE "\"" "\\\"" escaped "${escaped}")
    string(REPLACE "\n" "\\n" escaped "${escaped}")
    string(REPLACE "\r" "\\r" escaped "${escaped}")
    set(${output} "${escaped}" PARENT_SCOPE)
endfunction()

json_escape(source_json "${source_dir}")
json_escape(build_json "${build_dir}")
json_escape(runtime_json "${build_dir}/worker-runtime")
set(marker_path "${share_dir}/development-layout.json")
set(marker_content
"{
  \"format\": \"playtest-deck-development-layout\",
  \"version\": 1,
  \"sourceDirectory\": \"${source_json}\",
  \"buildDirectory\": \"${build_json}\",
  \"runtimeDirectory\": \"${runtime_json}\"
}
"
)
set(marker_changed TRUE)
if(EXISTS "${marker_path}")
    file(READ "${marker_path}" existing_marker)
    if(existing_marker STREQUAL marker_content)
        set(marker_changed FALSE)
    endif()
endif()
if(marker_changed)
    file(WRITE "${marker_path}" "${marker_content}")
endif()
