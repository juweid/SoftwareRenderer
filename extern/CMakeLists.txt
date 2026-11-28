include(FetchContent)

FetchContent_Declare(
	glm
	GIT_REPOSITORY https://github.com/g-truc/glm.git
	GIT_TAG        1.0.1
	GIT_SHALLOW    TRUE
)

FetchContent_Declare(
	PixelWindow
	GIT_REPOSITORY https://github.com/juweid/PixelWindow.git
	GIT_TAG        d70e3c17a0bb5474fd683d2ef2d3476aeb5a4127
	GIT_SUBMODULES extern/Glad extern/glfw
)

FetchContent_MakeAvailable(glm)

FetchContent_GetProperties(PixelWindow)
if(NOT pixelwindow_POPULATED)
	cmake_policy(PUSH)
	if(POLICY CMP0169)
		cmake_policy(SET CMP0169 OLD)
	endif()
	FetchContent_Populate(PixelWindow)
	cmake_policy(POP)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux"
	AND EXISTS "${pixelwindow_SOURCE_DIR}/extern/Glad"
	AND NOT EXISTS "${pixelwindow_SOURCE_DIR}/extern/glad")
	file(CREATE_LINK
		"${pixelwindow_SOURCE_DIR}/extern/Glad"
		"${pixelwindow_SOURCE_DIR}/extern/glad"
		SYMBOLIC
	)
endif()

add_subdirectory("${pixelwindow_SOURCE_DIR}" "${pixelwindow_BINARY_DIR}")