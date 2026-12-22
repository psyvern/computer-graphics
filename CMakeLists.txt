cmake_minimum_required(VERSION 4.0)
project(CG)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 23)

find_package(OpenGL REQUIRED)
find_package(OpenAL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)
find_package(assimp REQUIRED)
find_package(Stb QUIET)

if (Stb_FOUND)
	set(STB_INCLUDE_DIR "${Stb_INCLUDE_DIR}")
elseif (EXISTS "${CMAKE_SOURCE_DIR}/stb/stb_image.h")
	set(STB_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/stb")
else()
	message(FATAL_ERROR "stb_image.h not found.")
endif()

if (CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
	message(FATAL_ERROR "Please select another Build Directory")
endif()

set(REFLECTCPP_YAML ON)
add_subdirectory(reflect-cpp)

add_custom_target(copy_assets ALL
	COMMAND ${CMAKE_COMMAND} -E copy_directory
		"${CMAKE_SOURCE_DIR}/assets"
		"$<TARGET_FILE_DIR:main>/assets"
	VERBATIM
)

add_custom_command(
	OUTPUT audio1.hpp
	COMMAND python "${CMAKE_SOURCE_DIR}/build.py" "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:main>/audio1.hpp"
	DEPENDS build.py assets
)

add_executable(main
	src/audio.cpp
	src/camera.cpp
	src/car.cpp
	src/collision.cpp
	src/color.cpp
	src/controls.cpp
	src/main.cpp
	src/mesh.cpp
	src/lighting.cpp
	src/objects.cpp
	audio1.hpp
)
target_include_directories(main PRIVATE "${STB_INCLUDE_DIR}")

target_compile_definitions(main PRIVATE
	GLM_ENABLE_EXPERIMENTAL
	STB_IMAGE_IMPLEMENTATION
)

add_dependencies(main copy_assets)

target_link_libraries(main
	PRIVATE
		OpenGL::GL
		OpenAL::OpenAL
		GLEW::GLEW
		glfw
		glm::glm
		assimp::assimp
		reflectcpp::reflectcpp
)
