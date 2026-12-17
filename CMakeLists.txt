cmake_minimum_required(VERSION 3.15)

# Build for Intel Macs by default (set before project()).
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
	set(CMAKE_OSX_ARCHITECTURES "x86_64" CACHE STRING "" FORCE)
endif()

project(TopoLines LANGUAGES CXX)

# Point this at your checkout of https://github.com/resolume/ffgl
set(FFGL_DIR "" CACHE PATH "Path to the resolume/ffgl repository")
if(NOT FFGL_DIR)
	message(FATAL_ERROR "Pass -DFFGL_DIR=/path/to/ffgl")
endif()

set(FFGL_BUILD_EXAMPLE_PLUGINS OFF CACHE BOOL "" FORCE)
add_subdirectory(${FFGL_DIR} ffgl-sdk)

add_library(TopoLines MODULE TopoLines.h TopoLines.cpp)
target_link_libraries(TopoLines PRIVATE ffgl::sdk)
target_compile_features(TopoLines PRIVATE cxx_std_14)

if(APPLE)
	find_library(OPENGL_FRAMEWORK OpenGL)
	find_library(COREFOUNDATION CoreFoundation)
	target_link_libraries(TopoLines PRIVATE ${OPENGL_FRAMEWORK} ${COREFOUNDATION})
	target_compile_options(TopoLines PRIVATE -O3 -mavx -msse4.2)
	set_target_properties(TopoLines PROPERTIES
		BUNDLE TRUE
		BUNDLE_EXTENSION "bundle"
		MACOSX_BUNDLE_GUI_IDENTIFIER "com.vj.TopoLines"
		MACOSX_BUNDLE_BUNDLE_NAME "TopoLines"
		MACOSX_BUNDLE_BUNDLE_VERSION "1.0"
		MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
		MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
		OSX_ARCHITECTURES "x86_64")
elseif(WIN32)
	set_target_properties(TopoLines PROPERTIES PREFIX "" SUFFIX ".dll")
endif()
