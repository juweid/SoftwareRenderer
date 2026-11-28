include(FetchContent)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	googletest
	GIT_REPOSITORY https://github.com/google/googletest.git
	GIT_TAG        v1.15.2
	GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(googletest)

add_executable(srTests
	"SoftwareRendererTests.cpp"
)

target_link_libraries(srTests PRIVATE
	SoftwareRenderer::SoftwareRenderer
	GTest::gtest_main
)

target_compile_definitions(srTests PRIVATE
	SR_ASSETS_DIR="${PROJECT_SOURCE_DIR}/examples/assets"
)

target_compile_options(srTests PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/W4>
	$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

include(GoogleTest)
gtest_discover_tests(srTests)

