cmake_minimum_required(VERSION 3.16)
project(SolarSystemOpenGL LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(GLUT REQUIRED)

add_executable(SolarSystem main.cpp)
target_link_libraries(SolarSystem PRIVATE OpenGL::GL OpenGL::GLU GLUT::GLUT)


file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/textures DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
