include(FetchContent)

FetchContent_Declare(
	LeptonMath
	GIT_REPOSITORY https://github.com/juweid/LeptonMath.git
	GIT_TAG        7a8a2dd99de53b2144fafbab8821912455aa0610
)

FetchContent_Declare(
	PixelWindow
	GIT_REPOSITORY https://github.com/juweid/PixelWindow.git
	GIT_TAG        d70e3c17a0bb5474fd683d2ef2d3476aeb5a4127
)

FetchContent_MakeAvailable(LeptonMath PixelWindow)