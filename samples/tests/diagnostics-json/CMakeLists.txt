get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# warnings and errors must be written to the --diagnostics file with their
# source location and the stations they refer to
therion_copy_files(data.th error.th thconfig-warnings thconfig-error)

foreach(CASE_NAME warnings error)
    if (CASE_NAME STREQUAL "error")
        set(EXPECT_EXIT 1)
    else()
        set(EXPECT_EXIT 0)
    endif()
    add_test(NAME samples-${SAMPLE_NAME}-${CASE_NAME}
        COMMAND ${CMAKE_COMMAND}
            "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
            -DTHERION=$<TARGET_FILE:therion>
            -DTHCONFIG=thconfig-${CASE_NAME}
            -DEXPECT_EXIT=${EXPECT_EXIT}
            -DREFERENCE=${CMAKE_CURRENT_SOURCE_DIR}/thconfig-${CASE_NAME}.json.ref
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check-diagnostics.cmake
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
