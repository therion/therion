set(LOCH_DEFINITIONS LOCH "LX${THPLATFORM}" GL_SILENCE_DEPRECATION TBB_SUPPRESS_DEPRECATED_MESSAGES=1)
if (LOCH_VTK_BRIDGE)
    list(APPEND LOCH_DEFINITIONS LOCH_VTK_BRIDGE)
endif()

# loch resource file
if (WIN32)
    # prepare list with wxWidgets include path flags for the resource compiler
    if (MSVC)
        set(LOCH_INCLUDE_FLAG_PREFIX "/I")
    else()
        set(LOCH_INCLUDE_FLAG_PREFIX "-I")
    endif()
    list(TRANSFORM wxWidgets_INCLUDE_DIRS PREPEND ${LOCH_INCLUDE_FLAG_PREFIX} OUTPUT_VARIABLE LOCH_WX_PATHS)

    if (MSVC)
        set(LOCH_RC_COMMAND ${CMAKE_RC_COMPILER} /fo ${CMAKE_CURRENT_BINARY_DIR}/loch.res ${LOCH_WX_PATHS} ${CMAKE_CURRENT_SOURCE_DIR}/loch.rc)
    else()
        set(LOCH_RC_COMMAND ${CMAKE_RC_COMPILER} -i ${CMAKE_CURRENT_SOURCE_DIR}/loch.rc ${LOCH_WX_PATHS} -J rc -o ${CMAKE_CURRENT_BINARY_DIR}/loch.res -O coff)
    endif()
    add_custom_command(COMMAND ${LOCH_RC_COMMAND}
                        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/loch.res
                        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/loch.rc ${CMAKE_CURRENT_SOURCE_DIR}/loch.ico
                        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                        COMMAND_EXPAND_LISTS)
    add_custom_target(generate_resource DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/loch.res)
endif()

include(LochSources)
# loch executable
add_executable(loch WIN32 ${LOCH_HEADERS} ${LOCH_SOURCES})
# we need to filter out include directories from wxWidgets cxx flags list, because we have to set them only as system headers to ignore warnings
set(CXX_FLAGS_WITHOUT_INCLUDE_DIRS ${wxWidgets_CXX_FLAGS_LIST})
list(FILTER CXX_FLAGS_WITHOUT_INCLUDE_DIRS EXCLUDE REGEX "-I/")
target_compile_options(loch PRIVATE ${CXX_FLAGS_WITHOUT_INCLUDE_DIRS})
target_compile_definitions(loch PRIVATE ${LOCH_DEFINITIONS} $<$<BOOL:${WIN32}>:WIN32_LEAN_AND_MEAN>)
target_include_directories(loch PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_include_directories(loch SYSTEM PRIVATE ${FREETYPE_INCLUDE_DIRS} ${wxWidgets_INCLUDE_DIRS} ${VTK_INCLUDE_DIRS})
target_link_libraries(loch PRIVATE
    common-utils
    TR
    ${wxWidgets_LIBRARIES}
    ${VTK_LIBRARIES} 
    ${FREETYPE_LIBRARIES}
    $<$<BOOL:${WIN32}>:${CMAKE_CURRENT_BINARY_DIR}/loch.res>
    fmt::fmt
)
if (LOCH_VTK_BRIDGE)
    vtk_module_autoinit(TARGETS loch MODULES ${VTK_LIBRARIES})
endif()
if (BUILD_TESTING AND LOCH_VTK_BRIDGE)
    add_executable(loch-vtk-text-atlas-test
        tests/vtk_text_atlas_test.cxx lxVTKTextAtlas.cxx)
    target_include_directories(loch-vtk-text-atlas-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_include_directories(loch-vtk-text-atlas-test SYSTEM PRIVATE
        ${FREETYPE_INCLUDE_DIRS} ${VTK_INCLUDE_DIRS})
    target_link_libraries(loch-vtk-text-atlas-test PRIVATE
        common-utils ${FREETYPE_LIBRARIES} ${VTK_LIBRARIES})
    vtk_module_autoinit(TARGETS loch-vtk-text-atlas-test MODULES ${VTK_LIBRARIES})
    add_test(NAME loch-vtk-text-atlas COMMAND loch-vtk-text-atlas-test)
    add_executable(loch-vtk-camera-test
        tests/vtk_camera_test.cxx
        lxVTKCamera.cxx lxData.cxx lxLRUD.cxx lxTriGeom.cxx lxImgIO.cxx lxSetup.cxx)
    target_compile_definitions(loch-vtk-camera-test PRIVATE LOCH_VTK_BRIDGE LOCH "LX${THPLATFORM}")
    target_compile_options(loch-vtk-camera-test PRIVATE ${CXX_FLAGS_WITHOUT_INCLUDE_DIRS})
    target_include_directories(loch-vtk-camera-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_include_directories(loch-vtk-camera-test SYSTEM PRIVATE
        ${FREETYPE_INCLUDE_DIRS} ${wxWidgets_INCLUDE_DIRS} ${VTK_INCLUDE_DIRS})
    target_link_libraries(loch-vtk-camera-test PRIVATE
        common-utils TR ${wxWidgets_LIBRARIES} ${VTK_LIBRARIES}
        ${JPEG_LIBRARIES} OpenGL::GLU fmt::fmt)
    vtk_module_autoinit(TARGETS loch-vtk-camera-test MODULES ${VTK_LIBRARIES})
    add_test(NAME loch-vtk-camera
        COMMAND loch-vtk-camera-test ${CMAKE_SOURCE_DIR}/samples/survex/use/use.3d)
    if (EXISTS ${CMAKE_SOURCE_DIR}/loch/baseline/dense-grid.lox)
        add_test(NAME loch-vtk-dense-coordinates
            COMMAND loch-vtk-camera-test
                ${CMAKE_SOURCE_DIR}/samples/survex/use/use.3d
                ${CMAKE_SOURCE_DIR}/loch/baseline/dense-grid.lox)
        if (EXISTS ${CMAKE_SOURCE_DIR}/loch/baseline/rabbit.lox)
            add_test(NAME loch-vtk-opaque-sources
                COMMAND loch-vtk-camera-test
                    ${CMAKE_SOURCE_DIR}/samples/survex/use/use.3d
                    ${CMAKE_SOURCE_DIR}/loch/baseline/dense-grid.lox
                    ${CMAKE_SOURCE_DIR}/loch/baseline/rabbit.lox)
        endif()
    endif()
endif()
add_dependencies(loch thversion)
if (WIN32)
    add_dependencies(loch generate_resource)
endif()

if (APPLE)
    set(ICONS "loch.app/Contents/Resources/loch.icns")
    target_sources(loch PRIVATE ${ICONS})
    set_target_properties(loch PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/loch.app/Contents/Info.plist"
    )
    set_source_files_properties(${ICONS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()

install(TARGETS loch 
    RUNTIME 
        COMPONENT loch-runtime
    BUNDLE
        DESTINATION "/Applications"
        COMPONENT loch-runtime
)

add_subdirectory(help)
add_subdirectory(locale)
