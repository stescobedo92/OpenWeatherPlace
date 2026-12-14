# Run the native entry point, including the platform's argv conversion.
unset(ENV{API_KEY})
set(ENV{OWP_HOME} "${CMAKE_CURRENT_BINARY_DIR}/cli-empty-profile")
foreach(city IN ITEMS "Mérida" "東京" "São Paulo" "Zürich")
    execute_process(
        COMMAND "${PROGRAM}" --json --offline "${city}"
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE diagnostic
        TIMEOUT 5 ENCODING UTF-8
    )
    if(NOT status STREQUAL "6" OR NOT output STREQUAL "")
        message(FATAL_ERROR "Expected an offline cache miss for ${city}. Exit code ${status}")
    endif()
    string(JSON code GET "${diagnostic}" code)
    if(NOT code STREQUAL "6")
        message(FATAL_ERROR "Unexpected JSON diagnostic for ${city}")
    endif()
endforeach()
