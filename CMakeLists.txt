cmake_minimum_required(VERSION 3.21)
project(NoteGit VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

function(notegit_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(notegit-core STATIC
    src/Diff.cpp
    src/GitRepository.cpp
    src/Vault.cpp
)
target_include_directories(notegit-core PUBLIC src)
target_link_libraries(notegit-core PUBLIC Qt6::Core)
notegit_warnings(notegit-core)

add_library(notegit-ui STATIC
    src/MainWindow.cpp
    src/HistoryView.cpp
    src/ChronicleView.cpp
    src/Theme.cpp
)
target_link_libraries(notegit-ui PUBLIC notegit-core Qt6::Widgets)
notegit_warnings(notegit-ui)

add_executable(notegit WIN32 src/main.cpp)
if(WIN32)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/notegit.ico" NOTEGIT_ICON)
    set(NOTEGIT_RC "${CMAKE_CURRENT_BINARY_DIR}/notegit.rc")
    file(WRITE "${NOTEGIT_RC}" "1 ICON \"${NOTEGIT_ICON}\"\n")
    target_sources(notegit PRIVATE "${NOTEGIT_RC}")
endif()
target_link_libraries(notegit PRIVATE notegit-ui)
notegit_warnings(notegit)

add_executable(notegit-ui-smoke tests/ui_smoke.cpp)
target_link_libraries(notegit-ui-smoke PRIVATE notegit-ui)
notegit_warnings(notegit-ui-smoke)

add_executable(notegit-core-test tests/core_test.cpp)
target_link_libraries(notegit-core-test PRIVATE notegit-core)
notegit_warnings(notegit-core-test)

enable_testing()
add_test(NAME core COMMAND notegit-core-test)
add_test(NAME ui COMMAND notegit-ui-smoke)
