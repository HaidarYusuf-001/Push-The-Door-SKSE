cmake_minimum_required(VERSION 4.2)
project(SmartDoorDirection VERSION 0.1.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Satu DLL untuk SE (1.5.97) dan AE (1.6.x, 1.7.x). VR dimatikan.
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/CommonLibSSE-NG CommonLibSSE EXCLUDE_FROM_ALL)
include(extern/CommonLibSSE-NG/cmake/CommonLibSSE.cmake)  # add_commonlibsse_plugin()

add_commonlibsse_plugin(${PROJECT_NAME}
	AUTHOR "TheTyphon001"
	SOURCES
		src/main.cpp
		src/DoorSwing.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE src)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /permissive-)

enable_testing()
add_executable(swing_test tests/swing_test.cpp)
target_include_directories(swing_test PRIVATE src)
add_test(NAME swing COMMAND swing_test)
