
add_executable(srExample "main.cpp")

target_link_libraries(srExample PRIVATE SoftwareRenderer::SoftwareRenderer)

target_compile_definitions(srExample PRIVATE
	SR_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

target_compile_options(srExample PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/W4>
	$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)