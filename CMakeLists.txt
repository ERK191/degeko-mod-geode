cmake_minimum_required(VERSION 3.21)
project(degeko_autodeco VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Geode REQUIRED)
geode_add_mod(${PROJECT_NAME} src/main.cpp)
