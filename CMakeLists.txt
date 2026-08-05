cmake_minimum_required(VERSION 3.22)
project(CubeWorldBetaTrainer VERSION 0.2.0 LANGUAGES CXX)

option(CUBEWORLD_BUILD_LIVE_VALIDATION "Build the opt-in live memory validation tool" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9b
    GIT_SHALLOW TRUE
)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui nlohmann_json)

add_library(imgui_dx11 STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
)
target_include_directories(imgui_dx11 PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_compile_definitions(imgui_dx11 PUBLIC
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)
target_link_libraries(imgui_dx11 PUBLIC d3d11 dxgi)

add_executable(CubeWorldBetaTrainer WIN32
    src/main.cpp
    src/AppUI.cpp
    src/ItemDatabase.cpp
    src/Logger.cpp
    src/PatchManager.cpp
    src/ProcessMemory.cpp
    src/SignatureScanner.cpp
    src/TrainerConfig.cpp
    src/TrainerEngine.cpp
)
target_include_directories(CubeWorldBetaTrainer PRIVATE include)
target_compile_definitions(CubeWorldBetaTrainer PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)
target_compile_options(CubeWorldBetaTrainer PRIVATE
    /W4 /permissive- /utf-8 /EHsc
)
target_link_libraries(CubeWorldBetaTrainer PRIVATE
    imgui_dx11
    nlohmann_json::nlohmann_json
    d3d11
    dxgi
    dwmapi
    psapi
    shell32
)

set_target_properties(CubeWorldBetaTrainer PROPERTIES
    OUTPUT_NAME "CubeWorld_Beta_Trainer"
)

add_custom_command(TARGET CubeWorldBetaTrainer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:CubeWorldBetaTrainer>/config"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:CubeWorldBetaTrainer>/cache"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/config/signatures.json"
        "$<TARGET_FILE_DIR:CubeWorldBetaTrainer>/config/signatures.json"
)

if(CUBEWORLD_BUILD_LIVE_VALIDATION)
    add_executable(CubeWorldLiveValidation
        tests/LiveValidation.cpp
        src/ItemDatabase.cpp
        src/Logger.cpp
        src/PatchManager.cpp
        src/ProcessMemory.cpp
        src/SignatureScanner.cpp
        src/TrainerConfig.cpp
        src/TrainerEngine.cpp
    )
    target_include_directories(CubeWorldLiveValidation PRIVATE include)
    target_compile_definitions(CubeWorldLiveValidation PRIVATE
        UNICODE
        _UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
    target_compile_options(CubeWorldLiveValidation PRIVATE
        /W4 /permissive- /utf-8 /EHsc
    )
    target_link_libraries(CubeWorldLiveValidation PRIVATE
        nlohmann_json::nlohmann_json
        psapi
        shell32
        user32
    )
endif()
