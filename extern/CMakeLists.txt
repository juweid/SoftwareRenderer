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
)

FetchContent_MakeAvailable(glm PixelWindow)