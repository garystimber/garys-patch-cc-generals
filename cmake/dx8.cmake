FetchContent_Declare(
    dx8
    GIT_REPOSITORY https://github.com/TheSuperHackers/min-dx8-sdk.git
    GIT_TAG        7bddff8c01f5fb931c3cb73d4aa8e66d303d97bc
)

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    FetchContent_MakeAvailable(dx8)
else()
    # The SDK has 32-bit libraries only. Take the headers; d3d8.dll is loaded at run time, and the few D3DX8 functions
    # that the game uses have to come from our own code.
    FetchContent_GetProperties(dx8)
    if(NOT dx8_POPULATED)
        FetchContent_Populate(dx8)
    endif()
    add_library(d3d8lib INTERFACE)
    target_include_directories(d3d8lib INTERFACE ${dx8_SOURCE_DIR})
    target_compile_definitions(d3d8lib INTERFACE BUILD_WITH_D3D8)
    if(WIN32)
        target_link_libraries(d3d8lib INTERFACE dinput8 dxguid legacy_stdio_definitions)
    endif()
endif()
