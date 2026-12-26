cmake_minimum_required(VERSION 3.24)
project(SafiraDispatch VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
option(SAFIRA_BUILD_GAME "Build the interactive game and desktop renderer" ON)

function(safira_options target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive- /EHsc)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(safira_sim
    src/world/city.cpp src/world/navigation.cpp
    src/drive/drive.cpp src/jobs/jobs.cpp src/life/life.cpp
    src/audio/mixer.cpp src/story/story.cpp src/session.cpp src/save.cpp
)
target_include_directories(safira_sim PUBLIC include)
safira_options(safira_sim)

if(SAFIRA_BUILD_GAME)
    include(FetchContent)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    # raylib 5.5, pinned for reproducible desktop builds.
    FetchContent_Declare(raylib
        URL https://github.com/raysan5/raylib/archive/c1ab645ca298a2801097931d1079b10ff7eb9df8.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(raylib)
    add_library(safira_render
        src/actors/actors.cpp src/actors/vehicles.cpp src/actors/people.cpp src/actors/portraits.cpp
        src/actors/fleet.cpp src/story/guide.cpp src/streets/atmosphere.cpp
        src/camera.cpp src/guidance.cpp src/photo.cpp src/ui/photo_ui.cpp src/ui/icon.cpp
        src/architecture/architecture.cpp src/architecture/grade.cpp
        src/streets/avenues.cpp src/streets/fixtures.cpp src/streets/gardens.cpp src/streets/harbor.cpp
        src/drive/trails.cpp src/audio/audio.cpp src/ui/lettering.cpp src/ui/ui.cpp
    )
    target_link_libraries(safira_render PUBLIC safira_sim raylib)
    safira_options(safira_render)

    add_executable(SafiraDispatch
        src/main.cpp src/game.cpp src/input.cpp src/display.cpp src/showcase.cpp
    )
    target_link_libraries(SafiraDispatch PRIVATE safira_render)
    safira_options(SafiraDispatch)
    if(MSVC)
        target_link_options(SafiraDispatch PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    endif()
    add_custom_command(TARGET SafiraDispatch POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets"
            "$<TARGET_FILE_DIR:SafiraDispatch>/assets")
    install(TARGETS SafiraDispatch RUNTIME DESTINATION .)
    install(DIRECTORY assets docs DESTINATION .)
    install(FILES README.md DESTINATION .)

    if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(Threads REQUIRED)
        add_executable(test_device tests/device.cpp)
        target_link_libraries(test_device PRIVATE safira_render Threads::Threads)
        safira_options(test_device)
    endif()
endif()

if(BUILD_TESTING)
    foreach(suite World Drive Jobs Life Audio Story Session Save Durability)
        string(TOLOWER "${suite}" stem)
        configure_file(tests/main.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/test_${stem}.cpp" @ONLY)
        add_executable(test_${stem} "tests/${stem}.cpp" "${CMAKE_CURRENT_BINARY_DIR}/test_${stem}.cpp")
        target_link_libraries(test_${stem} PRIVATE safira_sim)
        safira_options(test_${stem})
        add_test(NAME "${suite}" COMMAND test_${stem})
        set_tests_properties("${suite}" PROPERTIES TIMEOUT 60)
    endforeach()
endif()
