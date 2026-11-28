

find_package(Threads REQUIRED)

set(INCLUDE_DIR "${PROJECT_SOURCE_DIR}/include/SoftwareRenderer")

set(SRC
	"${INCLUDE_DIR}/RenderPipeline.h"
	"${INCLUDE_DIR}/Renderer.h"
	"${INCLUDE_DIR}/RenderSurface.h"
	"${INCLUDE_DIR}/PixelWindowSurface.h"
	"${INCLUDE_DIR}/Vertex.h"
	"${INCLUDE_DIR}/DataBuffer.h"
	"${INCLUDE_DIR}/BufferArray.h"
	"${INCLUDE_DIR}/BufferManager.h"
	"${INCLUDE_DIR}/VertexShader.h"
	"${INCLUDE_DIR}/FragmentShader.h"
	"${INCLUDE_DIR}/GeometryShader.h"
	"${INCLUDE_DIR}/ZBuffer.h"
	"${INCLUDE_DIR}/ModelLoader.h"
	"${INCLUDE_DIR}/ThreadPool.h"
	"RenderPipeline.cpp"
	"Renderer.cpp"
	"Vertex.cpp"
	"BufferArray.cpp"
	"VertexShader.cpp"
	"FragmentShader.cpp"
	"GeometryShader.cpp"
	"ZBuffer.cpp"
	"ModelLoader.cpp"
)

add_library(SoftwareRenderer ${SRC})
add_library(SoftwareRenderer::SoftwareRenderer ALIAS SoftwareRenderer)

target_compile_features(SoftwareRenderer PUBLIC cxx_std_20)

target_include_directories(SoftwareRenderer PUBLIC "${PROJECT_SOURCE_DIR}/include")

target_link_libraries(SoftwareRenderer PUBLIC
	PixelWindow
	glm::glm
	Threads::Threads
)

target_compile_options(SoftwareRenderer PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/W4>
	$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)