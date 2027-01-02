cmake_minimum_required(VERSION 4.2)
project(PushTheDoor VERSION 0.5.1 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# One DLL for SE (1.5.97) and AE (1.6.x, 1.7.x). VR is disabled.
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/CommonLibSSE-NG CommonLibSSE EXCLUDE_FROM_ALL)
include(extern/CommonLibSSE-NG/cmake/CommonLibSSE.cmake)  # add_commonlibsse_plugin()

add_commonlibsse_plugin(${PROJECT_NAME}
	AUTHOR "TheTyphon001"
	SOURCES
		src/main.cpp
		src/DoorSwing.cpp
		src/AutoOpen.cpp
		src/Unstuck.cpp
		src/DoorExclusion.cpp
		src/Clearance.cpp
		src/Passable.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE src)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /permissive-)

enable_testing()
foreach(test swing_test approach_test stuck_test exclusion_test clearance_test)
	add_executable(${test} tests/${test}.cpp)
	target_include_directories(${test} PRIVATE src)
	add_test(NAME ${test} COMMAND ${test})
endforeach()
