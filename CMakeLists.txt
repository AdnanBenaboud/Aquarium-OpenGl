cmake_minimum_required(VERSION 3.10.0)
project(Aquarium-OpenGl VERSION 0.1.0 LANGUAGES C CXX)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)

add_executable(Aquarium-OpenGl src/main.cpp src/glad.c src/aquarium.cpp src/poisson.cpp src/predateur.cpp)

target_include_directories(Aquarium-OpenGl PRIVATE include)

target_link_libraries(Aquarium-OpenGl PRIVATE OpenGL::GL glfw)
file(COPY ${CMAKE_SOURCE_DIR}/shaders DESTINATION ${CMAKE_BINARY_DIR})
file(COPY ${CMAKE_SOURCE_DIR}/textures DESTINATION ${CMAKE_BINARY_DIR})
