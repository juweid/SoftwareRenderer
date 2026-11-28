#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <gtest/gtest.h>

#include <SoftwareRenderer/FragmentShader.h>
#include <SoftwareRenderer/GeometryShader.h>
#include <SoftwareRenderer/ModelLoader.h>
#include <SoftwareRenderer/RenderPipeline.h>
#include <SoftwareRenderer/RenderSurface.h>
#include <SoftwareRenderer/ThreadPool.h>
#include <SoftwareRenderer/VertexShader.h>

namespace {

constexpr int kColorRed = static_cast<int>(0xFF0000FFu);   // ABGR for (1, 0, 0, 1)
constexpr int kColorGreen = static_cast<int>(0xFF00FF00u); // ABGR for (0, 1, 0, 1)
constexpr int kColorBlue = static_cast<int>(0xFFFF0000u);  // ABGR for (0, 0, 1, 1)
constexpr int kColorWhite = static_cast<int>(0xFFFFFFFFu);

std::filesystem::path writeTempObjFile(const std::string& filename, const std::string& content) {
	const auto path = std::filesystem::temp_directory_path() / filename;
	std::ofstream out(path, std::ios::binary);
	out.write(content.data(), static_cast<std::streamsize>(content.size()));
	return path;
}

size_t countPixelsMatching(const sr::MemoryRenderSurface& surface, int color) {
	const auto& pixels = surface.getPixels();
	return static_cast<size_t>(std::count(pixels.begin(), pixels.end(), color));
}

size_t countNonZeroPixels(const sr::MemoryRenderSurface& surface) {
	const auto& pixels = surface.getPixels();
	return static_cast<size_t>(std::count_if(pixels.begin(), pixels.end(), [](int c) { return c != 0; }));
}

glm::mat4 makePerspectiveProjection(float nearPlane, int width, int height) {
	glm::mat4 mat{ 0.0f };
	mat[0][0] = static_cast<float>(height) / static_cast<float>(width);
	mat[1][1] = 1.0f;
	mat[2][2] = -1.0f;
	mat[3][2] = -2.0f * nearPlane;
	mat[2][3] = -1.0f;
	return mat;
}

class PassthroughVertexShader : public sr::VertexShader {
public:
	glm::mat4 transform{ 1.0f };
	bool readColorAttribute = false;

	void main() override {
		const auto pos = this->getVertexAttribute<3>(0);
		this->out_position = this->transform * sr::vec4(pos, 1.0f);
		if (this->readColorAttribute) {
			this->out_color = sr::vec4(this->getVertexAttribute<3>(1), 1.0f);
		}
	}
};

class SolidColorFragmentShader : public sr::FragmentShader {
public:
	sr::vec4 color;

	explicit SolidColorFragmentShader(sr::vec4 c) : color(c) {}

protected:
	void main() override {
		this->out_color = this->color;
	}

	std::unique_ptr<sr::FragmentShader> clone() const override {
		return std::make_unique<SolidColorFragmentShader>(*this);
	}
};

class VertexColorFragmentShader : public sr::FragmentShader {
protected:
	void main() override {
		this->out_color = this->in_color;
	}

	std::unique_ptr<sr::FragmentShader> clone() const override {
		return std::make_unique<VertexColorFragmentShader>(*this);
	}
};

class OverrideColorGeometryShader : public sr::GeometryShader {
public:
	sr::vec4 overrideColor;

	explicit OverrideColorGeometryShader(sr::vec4 c) : overrideColor(c) {}

protected:
	void main() override {
		this->out_positions = this->in_positions;
		this->out_normals = this->in_normals;
		this->out_colors = { this->overrideColor, this->overrideColor, this->overrideColor };
	}

	std::unique_ptr<sr::GeometryShader> clone() const override {
		return std::make_unique<OverrideColorGeometryShader>(*this);
	}
};

int uploadIndexedMesh(sr::RenderPipeline& pipeline,
                      const std::vector<float>& positions,
                      const std::vector<int>& indices,
                      const std::vector<float>* colors = nullptr) {
	const int vao = pipeline.createBufferArray();
	pipeline.bindBufferArray(vao);

	const int posBuf = pipeline.bufferFloatData<3>(positions);
	pipeline.storeBufferInBufferArray(0, posBuf);

	if (colors != nullptr) {
		const int colorBuf = pipeline.bufferFloatData<3>(*colors);
		pipeline.storeBufferInBufferArray(1, colorBuf);
	}

	const int idxBuf = pipeline.createIndexBuffer(indices);
	pipeline.bindIndexBuffer(idxBuf);
	return vao;
}

} // namespace

// --- Headless Rendering Tests ---

TEST(RenderPipelineTest, RasterizesTriangleWithExpectedColorAndArea) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(100, 100);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	// CCW triangle in NDC: base spans [-0.5, 0.5] (50 px), height spans [-0.5, 0.5] (50 px) -> area ~ 1250 px
	const std::vector<float> positions = {
		-0.5f, -0.5f, 0.0f,
		 0.5f, -0.5f, 0.0f,
		 0.0f,  0.5f, 0.0f,
	};
	const std::vector<int> indices = { 0, 1, 2 };
	uploadIndexedMesh(pipeline, positions, indices);

	auto vs = std::make_shared<PassthroughVertexShader>();
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.0f, 0.0f, 0.0f, 1.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();

	// Center pixel (50, 50) lies strictly inside the triangle; corners lie outside
	EXPECT_EQ(surface->getPixel(50, 50), kColorRed);
	EXPECT_EQ(surface->getPixel(0, 0), 0);
	EXPECT_EQ(surface->getPixel(99, 99), 0);

	const size_t redPixels = countPixelsMatching(*surface, kColorRed);
	EXPECT_NEAR(static_cast<double>(redPixels), 1250.0, 100.0);
}

TEST(RenderPipelineTest, ZBufferOcclusionIsIndependentOfDrawOrder) {
	// Near red triangle (z = 0.2) covers center; far blue triangle (z = 0.8) covers a larger region
	const std::vector<float> nearPositions = {
		-0.4f, -0.4f, 0.2f,
		 0.4f, -0.4f, 0.2f,
		 0.0f,  0.4f, 0.2f,
	};
	const std::vector<float> farPositions = {
		-0.9f, -0.9f, 0.8f,
		 0.9f, -0.9f, 0.8f,
		 0.0f,  0.9f, 0.8f,
	};
	const std::vector<int> indices = { 0, 1, 2 };

	for (bool drawFarFirst : { true, false }) {
		auto surface = std::make_shared<sr::MemoryRenderSurface>(100, 100);
		sr::RenderPipeline pipeline;
		pipeline.setRenderSurface(surface);

		const int nearVao = uploadIndexedMesh(pipeline, nearPositions, indices);
		const int farVao = uploadIndexedMesh(pipeline, farPositions, indices);

		auto vs = std::make_shared<PassthroughVertexShader>();
		auto redFs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.0f, 0.0f, 0.0f, 1.0f));
		auto blueFs = std::make_shared<SolidColorFragmentShader>(sr::vec4(0.0f, 0.0f, 1.0f, 1.0f));
		pipeline.bindVertexShader(vs);

		pipeline.beginFrame();
		if (drawFarFirst) {
			pipeline.bindBufferArray(farVao);
			pipeline.bindFragmentShader(blueFs);
			pipeline.draw(sr::RenderMode::TRIANGLE, 3);

			pipeline.bindBufferArray(nearVao);
			pipeline.bindFragmentShader(redFs);
			pipeline.draw(sr::RenderMode::TRIANGLE, 3);
		} else {
			pipeline.bindBufferArray(nearVao);
			pipeline.bindFragmentShader(redFs);
			pipeline.draw(sr::RenderMode::TRIANGLE, 3);

			pipeline.bindBufferArray(farVao);
			pipeline.bindFragmentShader(blueFs);
			pipeline.draw(sr::RenderMode::TRIANGLE, 3);
		}
		pipeline.endFrame();

		// Overlapping center must always be red; lower-left inside far triangle only must be blue
		EXPECT_EQ(surface->getPixel(50, 50), kColorRed) << "drawFarFirst=" << drawFarFirst;
		EXPECT_EQ(surface->getPixel(20, 85), kColorBlue) << "drawFarFirst=" << drawFarFirst;
	}
}

TEST(RenderPipelineTest, BackfaceCullingSkipsClockwiseTriangles) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(80, 80);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	// Clockwise (back-facing) triangle in NDC
	const std::vector<float> positions = {
		-0.5f, -0.5f, 0.0f,
		 0.0f,  0.5f, 0.0f,
		 0.5f, -0.5f, 0.0f,
	};
	const std::vector<int> indices = { 0, 1, 2 };
	uploadIndexedMesh(pipeline, positions, indices);

	auto vs = std::make_shared<PassthroughVertexShader>();
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.0f, 0.0f, 0.0f, 1.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	pipeline.enableBackfaceCulling();
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);

	pipeline.disableBackfaceCulling();
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_GT(countPixelsMatching(*surface, kColorRed), 500u);
}

TEST(RenderPipelineTest, ClipsTrianglesAgainstNearPlane) {
	constexpr int kSize = 100;
	auto surface = std::make_shared<sr::MemoryRenderSurface>(kSize, kSize);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);
	pipeline.disableBackfaceCulling();

	auto vs = std::make_shared<PassthroughVertexShader>();
	vs->transform = makePerspectiveProjection(0.5f, kSize, kSize);
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(0.0f, 1.0f, 0.0f, 1.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	const std::vector<int> indices = { 0, 1, 2 };

	// Case 1: All 3 vertices behind the near plane (z > -0.5) -> fully clipped
	const int outsideVao = uploadIndexedMesh(pipeline, {
		-0.5f, -0.5f, -0.1f,
		 0.5f, -0.5f, -0.1f,
		 0.0f,  0.5f, -0.1f,
	}, indices);

	pipeline.bindBufferArray(outsideVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);

	// Case 2: 1 vertex inside (z = -2.0), 2 vertices behind near plane (z = -0.1) -> 1 clipped triangle
	const int oneInsideVao = uploadIndexedMesh(pipeline, {
		-1.0f, -1.0f, -0.1f,
		 1.0f, -1.0f, -0.1f,
		 0.0f,  0.5f, -2.0f,
	}, indices);

	pipeline.bindBufferArray(oneInsideVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_GT(countPixelsMatching(*surface, kColorGreen), 0u);

	// Case 3: 2 vertices inside (z = -2.0), 1 vertex behind near plane (z = -0.1) -> 2 clipped triangles
	const int twoInsideVao = uploadIndexedMesh(pipeline, {
		-1.0f, -0.5f, -2.0f,
		 1.0f, -0.5f, -2.0f,
		 0.0f,  1.0f, -0.1f,
	}, indices);

	pipeline.bindBufferArray(twoInsideVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_GT(countPixelsMatching(*surface, kColorGreen), 0u);
}

TEST(RenderPipelineTest, ExecutesVertexGeometryAndFragmentShadersEndToEnd) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(80, 80);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	const std::vector<float> positions = {
		-0.6f, -0.6f, 0.0f,
		 0.6f, -0.6f, 0.0f,
		 0.0f,  0.6f, 0.0f,
	};
	const std::vector<float> vertexColors = {
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
	};
	const std::vector<int> indices = { 0, 1, 2 };
	uploadIndexedMesh(pipeline, positions, indices, &vertexColors);

	auto vs = std::make_shared<PassthroughVertexShader>();
	vs->readColorAttribute = true;
	auto fs = std::make_shared<VertexColorFragmentShader>();
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	// Without geometry shader, vertex color (red) flows to fragment shader
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(surface->getPixel(40, 40), kColorRed);

	// With geometry shader overriding color to green, output becomes green
	auto gs = std::make_shared<OverrideColorGeometryShader>(sr::vec4(0.0f, 1.0f, 0.0f, 1.0f));
	pipeline.bindGeometryShader(gs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(surface->getPixel(40, 40), kColorGreen);

	// Geometry shader modifying both vertex positions and colors across multiple triangles
	class TranslateAndRecolorGeometryShader : public sr::GeometryShader {
	public:
		sr::vec4 offset;
		sr::vec4 color;
		TranslateAndRecolorGeometryShader(sr::vec4 o, sr::vec4 c) : offset(o), color(c) {}
	protected:
		void main() override {
			for (size_t i = 0; i < 3; ++i) {
				this->out_positions[i] = this->in_positions[i] + this->offset;
				this->out_colors[i] = this->color;
				this->out_normals[i] = this->in_normals[i];
			}
		}
		std::unique_ptr<sr::GeometryShader> clone() const override {
			return std::make_unique<TranslateAndRecolorGeometryShader>(*this);
		}
	};

	auto translateGs = std::make_shared<TranslateAndRecolorGeometryShader>(
		sr::vec4(0.4f, 0.0f, 0.0f, 0.0f),
		sr::vec4(0.0f, 0.0f, 1.0f, 1.0f));
	pipeline.bindGeometryShader(translateGs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	// Triangle shifted right by +0.4 NDC (+16 px): center moved from x=40 to x=56
	EXPECT_EQ(surface->getPixel(56, 40), kColorBlue);
	EXPECT_EQ(surface->getPixel(20, 40), 0);
}

TEST(RenderPipelineTest, WireframeModeDrawsEdgesWithoutFillingInterior) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(100, 100);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	const std::vector<float> positions = {
		-0.6f, -0.6f, 0.0f,
		 0.6f, -0.6f, 0.0f,
		 0.0f,  0.6f, 0.0f,
	};
	const std::vector<int> indices = { 0, 1, 2 };
	uploadIndexedMesh(pipeline, positions, indices);

	auto vs = std::make_shared<PassthroughVertexShader>();
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.0f, 0.0f, 0.0f, 1.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE_WIREFRAME, 3);
	pipeline.endFrame();

	// Center interior stays empty, while white wireframe edge pixels are drawn
	EXPECT_EQ(surface->getPixel(50, 50), 0);
	EXPECT_GT(countPixelsMatching(*surface, kColorWhite), 100u);
}

TEST(RenderPipelineTest, HandlesDynamicSurfaceResizeBetweenFrames) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(64, 64);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	const std::vector<float> positions = {
		-0.5f, -0.5f, 0.0f,
		 0.5f, -0.5f, 0.0f,
		 0.0f,  0.5f, 0.0f,
	};
	const std::vector<int> indices = { 0, 1, 2 };
	uploadIndexedMesh(pipeline, positions, indices);

	auto vs = std::make_shared<PassthroughVertexShader>();
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(0.0f, 0.0f, 1.0f, 1.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(surface->getPixel(32, 32), kColorBlue);

	surface->resize(128, 96);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(surface->getPixel(64, 48), kColorBlue);
	EXPECT_EQ(surface->getPixel(0, 0), 0);
}

TEST(RenderPipelineTest, MultithreadedBatchRenderingIsDeterministicAndZOrdered) {
	// 600 overlapping triangles -> 6 worker batches dispatched across ThreadPool<16>
	constexpr int kTriangleCount = 600;
	constexpr int kFrontTriangle = 347; // guaranteed inside a worker batch

	std::vector<float> positions;
	std::vector<float> colors;
	std::vector<int> indices;
	positions.reserve(kTriangleCount * 9);
	colors.reserve(kTriangleCount * 9);
	indices.reserve(kTriangleCount * 3);

	for (int t = 0; t < kTriangleCount; ++t) {
		const bool isFront = (t == kFrontTriangle);
		const float halfSize = isFront ? 0.35f : 0.85f;
		const float z = isFront
			? 0.05f
			: (0.15f + 0.80f * (static_cast<float>(t) / static_cast<float>(kTriangleCount)));

		positions.insert(positions.end(), {
			-halfSize, -halfSize, z,
			 halfSize, -halfSize, z,
			 0.0f,      halfSize, z,
		});

		const float r = isFront ? 1.0f : 0.0f;
		const float g = isFront ? 0.0f : (0.2f + 0.8f * static_cast<float>(t % 50) / 50.0f);
		const float b = isFront ? 0.0f : (0.2f + 0.8f * static_cast<float>(t) / static_cast<float>(kTriangleCount));
		for (int v = 0; v < 3; ++v) {
			colors.insert(colors.end(), { r, g, b });
		}

		const int base = t * 3;
		indices.insert(indices.end(), { base, base + 1, base + 2 });
	}

	auto vs = std::make_shared<PassthroughVertexShader>();
	vs->readColorAttribute = true;
	auto fs = std::make_shared<VertexColorFragmentShader>();

	std::vector<std::vector<int>> frames;
	for (int run = 0; run < 3; ++run) {
		auto surface = std::make_shared<sr::MemoryRenderSurface>(100, 100);
		sr::RenderPipeline pipeline;
		pipeline.setRenderSurface(surface);
		uploadIndexedMesh(pipeline, positions, indices, &colors);
		pipeline.bindVertexShader(vs);
		pipeline.bindFragmentShader(fs);

		pipeline.beginFrame();
		pipeline.draw(sr::RenderMode::TRIANGLE, kTriangleCount * 3);
		pipeline.endFrame();

		// Frontmost worker-thread triangle must always win at the center
		EXPECT_EQ(surface->getPixel(50, 50), kColorRed) << "run=" << run;
		EXPECT_GT(countNonZeroPixels(*surface), 3000u) << "run=" << run;
		frames.push_back(surface->getPixels());
	}

	EXPECT_EQ(frames[0], frames[1]);
	EXPECT_EQ(frames[0], frames[2]);
}

TEST(RenderPipelineTest, MultithreadedTeapotMeshRendersDeterministically) {
	const auto teapotPath = std::filesystem::path(SR_ASSETS_DIR) / "teapot.obj";
	const auto model = sr::loadObj(teapotPath.string());
	ASSERT_TRUE(model.has_value());
	const auto& [positions, indices] = model.value();
	ASSERT_GE(indices.size() / 3u, 200u); // ensures multiple ThreadPool batches

	class TeapotVertexShader : public sr::VertexShader {
	public:
		glm::mat4 proj;
		explicit TeapotVertexShader(glm::mat4 p) : proj(p) {}
		void main() override {
			auto p = sr::vec4(this->getVertexAttribute<3>(0), 1.0f);
			p -= sr::vec4(0.0f, 0.2f, 2.2f, 0.0f);
			this->out_position = this->proj * p;
		}
	};

	auto vs = std::make_shared<TeapotVertexShader>(makePerspectiveProjection(0.5f, 128, 128));
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(0.8f, 0.6f, 0.2f, 1.0f));

	std::vector<std::vector<int>> frames;
	for (int run = 0; run < 2; ++run) {
		auto surface = std::make_shared<sr::MemoryRenderSurface>(128, 128);
		sr::RenderPipeline pipeline;
		pipeline.setRenderSurface(surface);
		uploadIndexedMesh(pipeline, positions, indices);
		pipeline.bindVertexShader(vs);
		pipeline.bindFragmentShader(fs);

		pipeline.beginFrame();
		pipeline.draw(sr::RenderMode::TRIANGLE, static_cast<int>(positions.size() / 3));
		pipeline.endFrame();

		EXPECT_GT(countNonZeroPixels(*surface), 500u);
		frames.push_back(surface->getPixels());
	}

	EXPECT_EQ(frames[0], frames[1]);
}

TEST(RenderPipelineTest, HandlesDegenerateAndOffscreenTrianglesSafely) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(64, 64);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);
	pipeline.disableBackfaceCulling();

	auto vs = std::make_shared<PassthroughVertexShader>();
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.0f, 0.0f, 0.0f, 1.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	const std::vector<int> indices = { 0, 1, 2 };

	// Degenerate zero-area horizontal triangle (dy == 0)
	const int degenVao = uploadIndexedMesh(pipeline, {
		-0.5f, 0.0f, 0.0f,
		 0.5f, 0.0f, 0.0f,
		 0.0f, 0.0f, 0.0f,
	}, indices);

	pipeline.bindBufferArray(degenVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);

	// Huge triangle extending far outside all 4 viewport borders -> must clamp safely and cover viewport
	const int hugeVao = uploadIndexedMesh(pipeline, {
		-5.0f, -5.0f, 0.0f,
		 5.0f, -5.0f, 0.0f,
		 0.0f,  5.0f, 0.0f,
	}, indices);

	pipeline.bindBufferArray(hugeVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(surface->getPixel(0, 0), kColorRed);
	EXPECT_EQ(surface->getPixel(32, 32), kColorRed);
	EXPECT_EQ(surface->getPixel(63, 63), kColorRed);
	EXPECT_EQ(countPixelsMatching(*surface, kColorRed), 64u * 64u);
}

TEST(RenderPipelineTest, DrawReturnsSafelyWhenVertexShaderOrBufferArrayIsMissing) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(32, 32);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.0f, 0.0f, 0.0f, 1.0f));
	pipeline.bindFragmentShader(fs);

	// 1. Neither vertex shader nor buffer array bound
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);

	// 2. Vertex shader bound, but no buffer array bound (currentBufferArray == -1)
	auto vs = std::make_shared<PassthroughVertexShader>();
	pipeline.bindVertexShader(vs);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);

	// 3. Buffer array bound, but vertex shader unbound/expired
	uploadIndexedMesh(pipeline, {
		-0.5f, -0.5f, 0.0f,
		 0.5f, -0.5f, 0.0f,
		 0.0f,  0.5f, 0.0f,
	}, { 0, 1, 2 });
	pipeline.bindVertexShader(std::weak_ptr<sr::VertexShader>{});
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);

	// 4. Both bound, but zero vertex count
	pipeline.bindVertexShader(vs);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 0);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);
}

TEST(RenderPipelineTest, InterpolatesVertexAttributesSmoothlyAcrossTriangle) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(100, 100);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	// Screen coords: (-0.8,-0.8)->(10,90) red, (0.8,-0.8)->(90,90) green, (0,0.8)->(50,10) blue
	const std::vector<float> positions = {
		-0.8f, -0.8f, 0.0f,
		 0.8f, -0.8f, 0.0f,
		 0.0f,  0.8f, 0.0f,
	};
	const std::vector<float> colors = {
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 1.0f,
	};
	const std::vector<int> indices = { 0, 1, 2 };
	uploadIndexedMesh(pipeline, positions, indices, &colors);

	auto vs = std::make_shared<PassthroughVertexShader>();
	vs->readColorAttribute = true;
	auto fs = std::make_shared<VertexColorFragmentShader>();
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();

	auto channelR = [](int abgr) { return abgr & 0xFF; };
	auto channelG = [](int abgr) { return (abgr >> 8) & 0xFF; };
	auto channelB = [](int abgr) { return (abgr >> 16) & 0xFF; };

	const int nearRed = surface->getPixel(18, 86);
	EXPECT_GT(channelR(nearRed), 180);
	EXPECT_GT(channelR(nearRed), channelG(nearRed));
	EXPECT_GT(channelR(nearRed), channelB(nearRed));

	const int nearGreen = surface->getPixel(82, 86);
	EXPECT_GT(channelG(nearGreen), 180);
	EXPECT_GT(channelG(nearGreen), channelR(nearGreen));
	EXPECT_GT(channelG(nearGreen), channelB(nearGreen));

	const int nearBlue = surface->getPixel(50, 18);
	EXPECT_GT(channelB(nearBlue), 180);
	EXPECT_GT(channelB(nearBlue), channelR(nearBlue));
	EXPECT_GT(channelB(nearBlue), channelG(nearBlue));

	const int center = surface->getPixel(50, 63);
	EXPECT_GT(channelR(center), 50);
	EXPECT_GT(channelG(center), 50);
	EXPECT_GT(channelB(center), 50);
}

TEST(RenderPipelineTest, EarlyZSkipStillAdvancesScanlineAttributes) {
	// Wide background gradient triangle (z = 0.5): red at bottom-left, green at bottom-right, blue at top
	const std::vector<float> bgPositions = {
		-0.9f, -0.9f, 0.5f,
		 0.9f, -0.9f, 0.5f,
		 0.0f,  0.9f, 0.5f,
	};
	const std::vector<float> bgColors = {
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 1.0f,
	};
	// Narrow closer occluder in the horizontal center (z = 0.1)
	const std::vector<float> occluderPositions = {
		-0.35f, -0.95f, 0.1f,
		 0.35f, -0.95f, 0.1f,
		 0.0f,   0.5f,  0.1f,
	};
	const std::vector<int> indices = { 0, 1, 2 };

	auto render = [&](bool withOccluder) {
		auto surface = std::make_shared<sr::MemoryRenderSurface>(100, 100);
		sr::RenderPipeline pipeline;
		pipeline.setRenderSurface(surface);

		const int bgVao = uploadIndexedMesh(pipeline, bgPositions, indices, &bgColors);
		const int occVao = uploadIndexedMesh(pipeline, occluderPositions, indices);

		auto vs = std::make_shared<PassthroughVertexShader>();
		auto whiteFs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.0f, 1.0f, 1.0f, 1.0f));
		auto gradFs = std::make_shared<VertexColorFragmentShader>();
		pipeline.bindVertexShader(vs);

		pipeline.beginFrame();
		if (withOccluder) {
			vs->readColorAttribute = false;
			pipeline.bindBufferArray(occVao);
			pipeline.bindFragmentShader(whiteFs);
			pipeline.draw(sr::RenderMode::TRIANGLE, 3);
		}
		vs->readColorAttribute = true;
		pipeline.bindBufferArray(bgVao);
		pipeline.bindFragmentShader(gradFs);
		pipeline.draw(sr::RenderMode::TRIANGLE, 3);
		pipeline.endFrame();

		return surface;
	};

	const auto baseline = render(false);
	const auto occluded = render(true);

	// Center on scanline y=85 is covered by the closer white occluder
	EXPECT_EQ(occluded->getPixel(50, 85), kColorWhite);

	// Unoccluded pixels on both left (x=18) and right (x=82) of the occluder must match the unoccluded render
	EXPECT_EQ(occluded->getPixel(18, 85), baseline->getPixel(18, 85));
	EXPECT_EQ(occluded->getPixel(82, 85), baseline->getPixel(82, 85));

	const int rightGreen = (occluded->getPixel(82, 85) >> 8) & 0xFF;
	EXPECT_GT(rightGreen, 180);
}

TEST(RenderPipelineTest, ClampsOutOfRangeFragmentColorsInsteadOfWrapping) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(40, 40);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);

	const std::vector<float> positions = {
		-0.8f, -0.8f, 0.0f,
		 0.8f, -0.8f, 0.0f,
		 0.0f,  0.8f, 0.0f,
	};
	uploadIndexedMesh(pipeline, positions, { 0, 1, 2 });

	auto vs = std::make_shared<PassthroughVertexShader>();
	// Values > 1.0 and < 0.0 must clamp to 255 and 0 rather than wrapping via & 0xFF
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(1.5f, -0.5f, 0.5f, 2.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();

	const uint32_t px = static_cast<uint32_t>(surface->getPixel(20, 20));
	EXPECT_EQ(px & 0xFFu, 255u);
	EXPECT_EQ((px >> 8) & 0xFFu, 0u);
	EXPECT_NEAR(static_cast<double>((px >> 16) & 0xFFu), 127.5, 1.0);
	EXPECT_EQ((px >> 24) & 0xFFu, 255u);
}

TEST(RenderPipelineTest, ClipsAgainstFarPlaneAndOrthographicNearPlane) {
	auto surface = std::make_shared<sr::MemoryRenderSurface>(100, 100);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);
	pipeline.disableBackfaceCulling();

	auto vs = std::make_shared<PassthroughVertexShader>();
	auto fs = std::make_shared<SolidColorFragmentShader>(sr::vec4(0.0f, 1.0f, 0.0f, 1.0f));
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	const std::vector<int> indices = { 0, 1, 2 };

	// 1. Completely beyond far plane (z = 1.5 > w = 1.0) -> fully clipped
	const int beyondFarVao = uploadIndexedMesh(pipeline, {
		-0.6f, -0.6f, 1.5f,
		 0.6f, -0.6f, 1.5f,
		 0.0f,  0.6f, 1.5f,
	}, indices);
	pipeline.bindBufferArray(beyondFarVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(countNonZeroPixels(*surface), 0u);

	// 2. Orthographic (w == 1 for all vertices) crossing near plane (z = -2 -> z = 0)
	// Previously divided by (out.w - in.w) == 0. Left half (x < 0) is inside z >= -1, right half (x > 0) is clipped.
	const int orthoNearVao = uploadIndexedMesh(pipeline, {
		-0.8f, -0.8f,  0.0f,
		 0.8f,  0.0f, -2.0f,
		-0.8f,  0.8f,  0.0f,
	}, indices);
	pipeline.bindBufferArray(orthoNearVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(surface->getPixel(25, 50), kColorGreen);
	EXPECT_EQ(surface->getPixel(75, 50), 0);

	// 3. Crossing far plane (z = 0 -> z = 2): left half inside z <= 1, right half clipped
	const int farCrossVao = uploadIndexedMesh(pipeline, {
		-0.8f, -0.8f, 0.0f,
		 0.8f,  0.0f, 2.0f,
		-0.8f,  0.8f, 0.0f,
	}, indices);
	pipeline.bindBufferArray(farCrossVao);
	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();
	EXPECT_EQ(surface->getPixel(25, 50), kColorGreen);
	EXPECT_EQ(surface->getPixel(75, 50), 0);
}

TEST(RenderPipelineTest, InterpolatesAttributesPerspectiveCorrectly) {
	constexpr int kSize = 100;
	auto surface = std::make_shared<sr::MemoryRenderSurface>(kSize, kSize);
	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);
	pipeline.disableBackfaceCulling();

	// Under makePerspectiveProjection(0.5, 100, 100), clip = (x, y, -z - 1, -z), so ndc = (x/-z, y/-z).
	// Left edge at z=-1 (w=1, Red) projects to x_ndc=-0.5 (x=25), y_ndc in [-0.5, 0.5].
	// Right vertex at z=-5 (w=5, Green) projects to x_ndc=+0.5 (x=75), y_ndc=0.0 (y=50).
	const std::vector<float> positions = {
		-0.5f, -0.5f, -1.0f,
		 2.5f,  0.0f, -5.0f,
		-0.5f,  0.5f, -1.0f,
	};
	const std::vector<float> colors = {
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
	};
	uploadIndexedMesh(pipeline, positions, { 0, 1, 2 }, &colors);

	auto vs = std::make_shared<PassthroughVertexShader>();
	vs->transform = makePerspectiveProjection(0.5f, kSize, kSize);
	vs->readColorAttribute = true;
	auto fs = std::make_shared<VertexColorFragmentShader>();
	pipeline.bindVertexShader(vs);
	pipeline.bindFragmentShader(fs);

	pipeline.beginFrame();
	pipeline.draw(sr::RenderMode::TRIANGLE, 3);
	pipeline.endFrame();

	// At screen midpoint (50, 50): perspective-correct gives R = 5/6 (~212), G = 1/6 (~42).
	// Affine interpolation would erroneously produce R ~ 127, G ~ 127.
	const int mid = surface->getPixel(50, 50);
	const int r = mid & 0xFF;
	const int g = (mid >> 8) & 0xFF;
	EXPECT_NEAR(static_cast<double>(r), 212.5, 10.0);
	EXPECT_NEAR(static_cast<double>(g), 42.5, 10.0);
}

// --- ModelLoader & ThreadPool Tests ---

TEST(ModelLoaderTest, LoadsLfAndCrlfObjFiles) {
	const std::string lfObj =
		"# simple triangle\n"
		"v 0 2 0\n"
		"v -2 -2 0\n"
		"v 2 -2 0\n"
		"f 1 2 3\n";

	const std::string crlfObj =
		"# simple triangle with CRLF and tabs\r\n"
		"v\t0\t2\t0\r\n"
		"v -2 -2 0\r\n"
		"v 2 -2 0\r\n"
		"f 1 2 3\r\n";

	const auto lfPath = writeTempObjFile("sr_test_lf.obj", lfObj);
	const auto crlfPath = writeTempObjFile("sr_test_crlf.obj", crlfObj);

	const auto lfModel = sr::loadObj(lfPath.string());
	const auto crlfModel = sr::loadObj(crlfPath.string());

	std::filesystem::remove(lfPath);
	std::filesystem::remove(crlfPath);

	ASSERT_TRUE(lfModel.has_value());
	ASSERT_TRUE(crlfModel.has_value());

	const auto& [lfPos, lfInd] = lfModel.value();
	const auto& [crlfPos, crlfInd] = crlfModel.value();

	EXPECT_EQ(lfPos.size(), 9u);
	EXPECT_EQ(lfInd, (std::vector<int>{ 0, 1, 2 }));
	EXPECT_FLOAT_EQ(lfPos[1], 1.0f);

	EXPECT_EQ(crlfPos, lfPos);
	EXPECT_EQ(crlfInd, lfInd);
}

TEST(ModelLoaderTest, HandlesInvalidAndMissingFiles) {
	EXPECT_FALSE(sr::loadObj("nonexistent_model_file_12345.obj").has_value());

	const auto badPath = writeTempObjFile("sr_test_bad.obj", "v 1 2\n");
	EXPECT_FALSE(sr::loadObj(badPath.string()).has_value());
	std::filesystem::remove(badPath);

	// Non-numeric vertex coordinate must return empty optional instead of throwing
	const auto badFloatPath = writeTempObjFile("sr_test_bad_float.obj", "v abc 1 2\n");
	EXPECT_FALSE(sr::loadObj(badFloatPath.string()).has_value());
	std::filesystem::remove(badFloatPath);

	// Non-numeric face index must return empty optional instead of throwing
	const auto badFacePath = writeTempObjFile("sr_test_bad_face.obj",
		"v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 xyz\n");
	EXPECT_FALSE(sr::loadObj(badFacePath.string()).has_value());
	std::filesystem::remove(badFacePath);

	// Out-of-bounds and zero face indices must be rejected
	const auto oobFacePath = writeTempObjFile("sr_test_oob_face.obj",
		"v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 99\n");
	EXPECT_FALSE(sr::loadObj(oobFacePath.string()).has_value());
	std::filesystem::remove(oobFacePath);

	const auto zeroFacePath = writeTempObjFile("sr_test_zero_face.obj",
		"v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 1 2\n");
	EXPECT_FALSE(sr::loadObj(zeroFacePath.string()).has_value());
	std::filesystem::remove(zeroFacePath);
}

TEST(ModelLoaderTest, ParsesSlashedAndRelativeObjFaceIndices) {
	const std::string objContent =
		"v 0 1 0\n"
		"v -1 -1 0\n"
		"v 1 -1 0\n"
		"f 1/1/1 2//2 3/3\n"
		"f -3/-1/-1 -2//-2 -1\n";

	const auto path = writeTempObjFile("sr_test_slashed.obj", objContent);
	const auto model = sr::loadObj(path.string());
	std::filesystem::remove(path);

	ASSERT_TRUE(model.has_value());
	const auto& [positions, indices] = model.value();
	EXPECT_EQ(positions.size(), 9u);
	EXPECT_EQ(indices, (std::vector<int>{ 0, 1, 2, 0, 1, 2 }));
}

TEST(ModelLoaderTest, LoadsBundledTeapotAsset) {
	const auto teapotPath = std::filesystem::path(SR_ASSETS_DIR) / "teapot.obj";
	const auto model = sr::loadObj(teapotPath.string());
	ASSERT_TRUE(model.has_value());

	const auto& [positions, indices] = model.value();
	EXPECT_GT(positions.size(), 0u);
	EXPECT_EQ(positions.size() % 3u, 0u);
	EXPECT_GT(indices.size(), 0u);
	EXPECT_EQ(indices.size() % 3u, 0u);
}

TEST(ThreadPoolTest, ExecutesJobsAndWaitsUntilIdle) {
	sr::ThreadPool<4> pool;
	std::atomic<int> counter{ 0 };

	for (int i = 0; i < 200; ++i) {
		pool.addJob([&counter] {
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.waitIdle();
	EXPECT_EQ(counter.load(), 200);
	EXPECT_FALSE(pool.isBusy());
}

TEST(ThreadPoolTest, DeactivateDefersJobsUntilActivated) {
	sr::ThreadPool<2> pool;
	pool.deactivate();

	std::atomic<int> counter{ 0 };
	for (int i = 0; i < 20; ++i) {
		pool.addJob([&counter] {
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	EXPECT_TRUE(pool.isBusy());
	pool.activate();
	pool.waitIdle();

	EXPECT_EQ(counter.load(), 20);
	EXPECT_FALSE(pool.isBusy());
}
