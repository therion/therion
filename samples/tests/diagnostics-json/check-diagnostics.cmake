# Run therion with --diagnostics and compare the file with a reference.
# Usage: cmake -DTHERION=<exe> -DTHCONFIG=<file> -DEXPECT_EXIT=<code> -DREFERENCE=<file> -P check-diagnostics.cmake
set(OUTPUT ${THCONFIG}.json)
file(REMOVE ${OUTPUT})
execute_process(COMMAND ${EMULATOR} ${THERION} --reproducible-output -q -L --diagnostics ${OUTPUT} ${THCONFIG}
                RESULT_VARIABLE EXIT_CODE)
if (NOT EXIT_CODE EQUAL EXPECT_EXIT)
    message(FATAL_ERROR "therion exit code ${EXIT_CODE}, expected ${EXPECT_EXIT}")
endif()
if (NOT EXISTS ${OUTPUT})
    message(FATAL_ERROR "${OUTPUT} not written")
endif()
file(READ ${OUTPUT} JSON)
# the version differs from build to build
string(REGEX REPLACE "\"therion\": \"[^\"]*\"" "\"therion\": \"VERSION\"" JSON "${JSON}")
file(READ ${REFERENCE} REF)
if (NOT JSON STREQUAL REF)
    message(FATAL_ERROR "${OUTPUT} differs from ${REFERENCE}:\n${JSON}")
endif()
