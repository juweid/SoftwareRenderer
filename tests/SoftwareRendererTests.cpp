#include <atomic>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <SoftwareRenderer/BufferArray.h>
#include <SoftwareRenderer/DataBuffer.h>
#include <SoftwareRenderer/ModelLoader.h>
#include <SoftwareRenderer/ThreadPool.h>
#include <SoftwareRenderer/Vertex.h>
#include <SoftwareRenderer/ZBuffer.h>

namespace {

std::filesystem::path writeTempObjFile(const std::string& filename, const std::string& content) {
	const auto path = std::filesystem::temp_directory_path() / filename;
	std::ofstream out(path, std::ios::binary);
	out.write(content.data(), static_cast<std::streamsize>(content.size()));
	return path;
}

} // namespace

TEST(ZBufferTest, InitializesToInfinityAndUpdatesDepth) {
	sr::ZBuffer zbuf(4, 3);
	EXPECT_EQ(zbuf.getWidth(), 4);
	EXPECT_EQ(zbuf.getHeight(), 3);
	EXPECT_EQ(zbuf.get(0, 0), std::numeric_limits<float>::infinity());
	EXPECT_EQ(zbuf.get(3, 2), std::numeric_limits<float>::infinity());

	zbuf.set(2, 1, 0.25f);
	EXPECT_FLOAT_EQ(zbuf.get(2, 1), 0.25f);

	zbuf.reset();
	EXPECT_EQ(zbuf.get(2, 1), std::numeric_limits<float>::infinity());
}

TEST(ZBufferTest, ResizeUpdatesDimensionsAndResets) {
	sr::ZBuffer zbuf(2, 2);
	zbuf.set(1, 1, 0.5f);

	zbuf.resize(8, 6);
	EXPECT_EQ(zbuf.getWidth(), 8);
	EXPECT_EQ(zbuf.getHeight(), 6);
	EXPECT_EQ(zbuf.get(1, 1), std::numeric_limits<float>::infinity());
	EXPECT_EQ(zbuf.get(7, 5), std::numeric_limits<float>::infinity());
}

TEST(DataBufferTest, ReadsFloatAndIntegerAttributes) {
	sr::FloatDataBuffer<3> positions({
		1.0f, 2.0f, 3.0f,
		4.0f, 5.0f, 6.0f
	});
	ASSERT_EQ(positions.getAttributeCount(), 2u);

	const auto v0 = positions.getVertexAttribute(0);
	const auto v1 = positions.getVertexAttribute(1);
	EXPECT_FLOAT_EQ(v0.x, 1.0f);
	EXPECT_FLOAT_EQ(v0.y, 2.0f);
	EXPECT_FLOAT_EQ(v0.z, 3.0f);
	EXPECT_FLOAT_EQ(v1.x, 4.0f);
	EXPECT_FLOAT_EQ(v1.y, 5.0f);
	EXPECT_FLOAT_EQ(v1.z, 6.0f);

	sr::IntegerDataBuffer<3> indices({ 0, 1, 2, 2, 3, 0 });
	ASSERT_EQ(indices.getAttributeCount(), 2u);
	const auto tri1 = indices.getVertexAttribute(1);
	EXPECT_EQ(tri1.x, 2);
	EXPECT_EQ(tri1.y, 3);
	EXPECT_EQ(tri1.z, 0);
}

TEST(BufferArrayTest, StoresAttributeAndIndexBuffers) {
	sr::BufferArray vao;
	EXPECT_FALSE(vao.hasIndexBuffer());

	vao.storeInAttributeList(0, 7);
	vao.storeInAttributeList(1, 42);
	EXPECT_EQ(vao.getBufferID(0), 7);
	EXPECT_EQ(vao.getBufferID(1), 42);

	vao.setIndexBuffer(3);
	EXPECT_TRUE(vao.hasIndexBuffer());
	EXPECT_EQ(vao.getIndexBuffer(), 3);
}

TEST(VertexTest, ArithmeticOperators) {
	sr::Vertex a{ { 1.0f, 2.0f, 3.0f, 1.0f }, { 0.2f, 0.4f, 0.6f, 1.0f }, { 0.0f, 1.0f, 0.0f } };
	sr::Vertex b{ { 4.0f, 5.0f, 6.0f, 1.0f }, { 0.8f, 0.6f, 0.4f, 0.0f }, { 1.0f, 0.0f, 0.0f } };

	const auto sum = a + b;
	EXPECT_FLOAT_EQ(sum.getPosition().x, 5.0f);
	EXPECT_FLOAT_EQ(sum.getPosition().y, 7.0f);
	EXPECT_FLOAT_EQ(sum.getPosition().z, 9.0f);
	EXPECT_FLOAT_EQ(sum.getNormal().x, 1.0f);
	EXPECT_FLOAT_EQ(sum.getNormal().y, 1.0f);

	const auto diff = b - a;
	EXPECT_FLOAT_EQ(diff.getPosition().x, 3.0f);
	EXPECT_FLOAT_EQ(diff.getPosition().y, 3.0f);
	EXPECT_FLOAT_EQ(diff.getPosition().z, 3.0f);

	const auto neg = -a;
	EXPECT_FLOAT_EQ(neg.getPosition().x, -1.0f);
	EXPECT_FLOAT_EQ(neg.getNormal().y, -1.0f);

	const auto scaled = 2.0f * a;
	EXPECT_FLOAT_EQ(scaled.getPosition().y, 4.0f);
	EXPECT_FLOAT_EQ(scaled.getColor().z, 1.2f);
}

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
	EXPECT_FLOAT_EQ(lfPos[1], 1.0f); // normalized by max abs coordinate (2.0)

	EXPECT_EQ(crlfPos, lfPos);
	EXPECT_EQ(crlfInd, lfInd);
}

TEST(ModelLoaderTest, HandlesInvalidAndMissingFiles) {
	EXPECT_FALSE(sr::loadObj("nonexistent_model_file_12345.obj").has_value());

	const auto badPath = writeTempObjFile("sr_test_bad.obj", "v 1 2\n");
	EXPECT_FALSE(sr::loadObj(badPath.string()).has_value());
	std::filesystem::remove(badPath);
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

