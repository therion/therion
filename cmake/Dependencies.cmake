# link libraries statically when crosscompiling
if (CMAKE_CROSSCOMPILING)
    set(BUILD_SHARED_LIBS OFF)
    set(CMAKE_EXE_LINKER_FLAGS "-static")
endif()

if (BUILD_THERION OR BUILD_LOCH)
    find_package(fmt REQUIRED)
endif()

# therion dependencies
if (BUILD_THERION)
    include(PROJ)
    include(Shapelib)
    find_package(ImageMagick COMPONENTS Magick++ REQUIRED)
endif()

# loch dependencies
if (BUILD_LOCH)
    if (LOCH_VTK_BRIDGE)
        set(LOCH_WX_MIN_VERSION 3.2.0)
        set(LOCH_VTK_RENDERING_COMPONENTS RenderingCore RenderingOpenGL2 RenderingFreeType RenderingLabel)
    else()
        set(LOCH_WX_MIN_VERSION 3.0.0)
    endif()
    find_package(wxWidgets ${LOCH_WX_MIN_VERSION} REQUIRED COMPONENTS core base gl xml html)
    find_package(VTK REQUIRED COMPONENTS
        CommonExecutionModel
        CommonDataModel
        CommonCore
        IOPLY
        FiltersCore
        FiltersHybrid
        IOLegacy
        jpeg
        png
        ${LOCH_VTK_RENDERING_COMPONENTS}
    )

    # We must check VTK version manually, doing so in find_package()
    # won't work for all the versions we support.
    if (VTK_MAJOR_VERSION LESS 9)
        message(FATAL_ERROR "At least VTK 9 required, version found: ${VTK_VERSION}")
    endif()
    if (LOCH_VTK_BRIDGE AND VTK_VERSION VERSION_LESS 9.3)
        message(FATAL_ERROR "The experimental wx/VTK bridge requires VTK 9.3 or newer (found ${VTK_VERSION})")
    endif()

    find_package(Freetype REQUIRED)
    find_package(PNG REQUIRED)
    find_package(JPEG REQUIRED)
    find_package(OpenGL REQUIRED)
    find_package(Gettext REQUIRED)
endif()
