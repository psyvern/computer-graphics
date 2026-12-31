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

if (EXISTS "${CMAKE_SOURCE_DIR}/reflect-cpp/CMakeLists.txt")
	set(REFLECTCPP_YAML ON)
	add_subdirectory(reflect-cpp)
else()
	find_package(reflectcpp CONFIG REQUIRED)
	if (MSVC)
		get_target_property(REFLECTCPP_INCLUDE_DIRS reflectcpp::reflectcpp INTERFACE_INCLUDE_DIRECTORIES)
		foreach(REFLECTCPP_INCLUDE_DIR IN LISTS REFLECTCPP_INCLUDE_DIRS)
			if (EXISTS "${REFLECTCPP_INCLUDE_DIR}/rfl/view_t.hpp")
				break()
			endif()
			unset(REFLECTCPP_INCLUDE_DIR)
		endforeach()
		if (NOT REFLECTCPP_INCLUDE_DIR AND VCPKG_INSTALLED_DIR AND VCPKG_TARGET_TRIPLET)
			set(REFLECTCPP_INCLUDE_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include")
		endif()

		if (NOT EXISTS "${REFLECTCPP_INCLUDE_DIR}/rfl/view_t.hpp")
			message(FATAL_ERROR "Could not locate the vcpkg reflect-cpp headers for the MSVC workaround.")
		endif()

		message(STATUS "Applying the MSVC reflect-cpp compatibility workaround.")
		function(patch_reflectcpp_header relative_path old_text new_text)
			set(header_path "${REFLECTCPP_INCLUDE_DIR}/${relative_path}")
			file(READ "${header_path}" header_contents)
			string(FIND "${header_contents}" "${new_text}" new_position)
			if (new_position EQUAL -1)
				string(FIND "${header_contents}" "${old_text}" old_position)
				if (NOT old_position EQUAL -1)
					string(REPLACE "${old_text}" "${new_text}" header_contents "${header_contents}")
					file(WRITE "${header_path}" "${header_contents}")
				endif()
			endif()
		endfunction()

		# MSVC 14.52 rejects this pattern when the template return type is deduced.
		patch_reflectcpp_header(
			"rfl/view_t.hpp"
			"using view_t =
    std::invoke_result_t<decltype(Processors<Ps...>::template process<
                                  T, internal::ptr_named_tuple_t<T>>),
                         internal::ptr_named_tuple_t<T>>;"
			"using view_t = decltype(Processors<Ps...>::template process<
                          T, internal::ptr_named_tuple_t<T>>(
    std::declval<internal::ptr_named_tuple_t<T>>()));"
		)
		patch_reflectcpp_header(
			"rfl/internal/processed_t.hpp"
			"  using type = typename remove_ptrs_nt<
      std::invoke_result_t<decltype(Processors<Ps...>::template process<
                                    StructType, PtrNamedTupleType>),
                           PtrNamedTupleType>>::NamedTupleType;"
			"  using type = typename remove_ptrs_nt<decltype(Processors<Ps...>::template process<
      StructType, PtrNamedTupleType>(std::declval<PtrNamedTupleType>()))>::NamedTupleType;"
		)
		patch_reflectcpp_header(
			"rfl/view_t.hpp"
			"#include <type_traits>"
			"#include <type_traits>
#include <utility>"
		)
		patch_reflectcpp_header(
			"rfl/internal/processed_t.hpp"
			"#include <type_traits>"
			"#include <type_traits>
#include <utility>"
		)
	endif()
endif()

add_custom_target(assets
	BYPRODUCTS
		"${CMAKE_CURRENT_BINARY_DIR}/assets.hpp"
		"${CMAKE_CURRENT_BINARY_DIR}/assets0.hpp"
		"${CMAKE_CURRENT_BINARY_DIR}/assets1.hpp"
		"${CMAKE_CURRENT_BINARY_DIR}/assets2.hpp"
		"${CMAKE_CURRENT_BINARY_DIR}/assets3.hpp"
		"${CMAKE_CURRENT_BINARY_DIR}/assets4.hpp"
		"${CMAKE_CURRENT_BINARY_DIR}/assets5.hpp"
		"${CMAKE_CURRENT_BINARY_DIR}/out0.cpp"
		"${CMAKE_CURRENT_BINARY_DIR}/out1.cpp"
		"${CMAKE_CURRENT_BINARY_DIR}/out2.cpp"
		"${CMAKE_CURRENT_BINARY_DIR}/out3.cpp"
		"${CMAKE_CURRENT_BINARY_DIR}/out4.cpp"
		"${CMAKE_CURRENT_BINARY_DIR}/out5.cpp"
	COMMAND python "${CMAKE_SOURCE_DIR}/build.py" "${CMAKE_SOURCE_DIR}/assets" "${CMAKE_CURRENT_BINARY_DIR}"
	COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${CMAKE_SOURCE_DIR}/assets/config.yaml"
		"${CMAKE_CURRENT_BINARY_DIR}/config.yaml"
)

add_executable(main
	"${CMAKE_CURRENT_BINARY_DIR}/out0.cpp"
	"${CMAKE_CURRENT_BINARY_DIR}/out1.cpp"
	"${CMAKE_CURRENT_BINARY_DIR}/out2.cpp"
	"${CMAKE_CURRENT_BINARY_DIR}/out3.cpp"
	"${CMAKE_CURRENT_BINARY_DIR}/out4.cpp"
	"${CMAKE_CURRENT_BINARY_DIR}/out5.cpp"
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
	src/sound.cpp
	src/texture.cpp
)

target_include_directories(main PRIVATE
	"${STB_INCLUDE_DIR}"
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${CMAKE_SOURCE_DIR}/src"
)

target_compile_definitions(main PRIVATE
	GLM_ENABLE_EXPERIMENTAL
	STB_IMAGE_IMPLEMENTATION
)

add_dependencies(main assets)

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

if (WIN32)
	add_custom_command(TARGET main POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
			$<TARGET_RUNTIME_DLLS:main>
			$<TARGET_FILE_DIR:main>
		COMMAND_EXPAND_LISTS
	)
endif()
