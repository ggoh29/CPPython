cmake_minimum_required(VERSION 3.16)
project(CPPython LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(cppython
    compiler/main.cpp
    compiler/frontend/lexer.cpp
    compiler/frontend/parser.cpp
    compiler/ir/linearizer.cpp
    compiler/bytecode/compiler.cpp
    compiler/vm/builtins.cpp
    compiler/vm/executor.cpp
)

target_include_directories(cppython PRIVATE compiler)
target_compile_options(cppython PRIVATE -Wall -Wextra)
