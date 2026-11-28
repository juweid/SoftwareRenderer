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
	GIT_TAG        51beaf91f305806ca33e6e340a31c416864fd8b2
)

FetchContent_MakeAvailable(glm PixelWindow)