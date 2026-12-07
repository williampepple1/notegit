cmake_minimum_required(VERSION 3.21)
project(NoteGit VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core)

add_library(notegit-core STATIC
    src/Diff.cpp
    src/GitRepository.cpp
    src/Vault.cpp
)
target_include_directories(notegit-core PUBLIC src)
target_link_libraries(notegit-core PUBLIC Qt6::Core)

add_executable(notegit-core-test tests/core_test.cpp)
target_link_libraries(notegit-core-test PRIVATE notegit-core)

if(MSVC)
    target_compile_options(notegit-core PRIVATE /W4)
    target_compile_options(notegit-core-test PRIVATE /W4)
else()
    target_compile_options(notegit-core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(notegit-core-test PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME core COMMAND notegit-core-test)
