cmake_minimum_required(VERSION 3.24)
project(SafiraDispatch VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)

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
    src/audio/mixer.cpp src/story/story.cpp src/session.cpp
)
target_include_directories(safira_sim PUBLIC include)
safira_options(safira_sim)

if(BUILD_TESTING)
    foreach(suite World Drive Jobs Life Audio Story)
        string(TOLOWER "${suite}" stem)
        configure_file(tests/main.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/test_${stem}.cpp" @ONLY)
        add_executable(test_${stem} "tests/${stem}.cpp" "${CMAKE_CURRENT_BINARY_DIR}/test_${stem}.cpp")
        target_link_libraries(test_${stem} PRIVATE safira_sim)
        safira_options(test_${stem})
        add_test(NAME "${suite}" COMMAND test_${stem})
        set_tests_properties("${suite}" PROPERTIES TIMEOUT 60)
    endforeach()
endif()
