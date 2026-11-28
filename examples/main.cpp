

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <vector>
#include <chrono>
#include <thread>
#include <utility>

#include <PixelWindow/PixelWindow.h>
#include <glm/glm.hpp>

#include <SoftwareRenderer/PixelWindowSurface.h>
#include <SoftwareRenderer/RenderPipeline.h>
#include <SoftwareRenderer/VertexShader.h>
#include <SoftwareRenderer/FragmentShader.h>
#include <SoftwareRenderer/ModelLoader.h>


class TestVertexShader : public sr::VertexShader {
private:
	glm::mat4 projectionMatrix{ 1.0f };
	glm::mat4 transformationMatrix{ 1.0f };
public:
	TestVertexShader() = default;

	void main() {
		//auto in_position = sr::vec4( 2 * this->getVertexAttribute<3>(0), 1.0f) - sr::vec4(-0.5f, 0, 0, 0);
		//in_position = transformationMatrix * in_position;
		//in_position = in_position - sr::vec4(-1.5f, 0, 1.5f, 0);
		
		auto in_position = sr::vec4(this->getVertexAttribute<3>(0), 1.0f);
		in_position = this->transformationMatrix * in_position;
		in_position = in_position - sr::vec4(0.0f, 0.5f, 1.5f, 0.0f);

		auto in_normal = sr::vec4(this->getVertexAttribute<3>(1), 0.0f);
		in_normal = transformationMatrix * in_normal;

		out_position = projectionMatrix * in_position;
		out_normal = glm::vec3(in_normal);
	}

	void setProjectionMatrix(const glm::mat4& mat) {
		this->projectionMatrix = mat;
	}

	void setTransformationMatrix(const glm::mat4& mat) {
		this->transformationMatrix = mat;
	}
};

class TestFragmentShader : public sr::FragmentShader {
private:
	sr::vec3 lightPosition = { 300, 300, 300 };
protected:
	void main() override {
		this->out_color = sr::vec4(0.5f * (this->in_normal + sr::vec3(1.0f, 1.0f, 1.0f)), 1.0f);
		//this->out_color = this->in_color;


		// Phong shading

		float kDiff = 1.0f;
		float kSpec = 1.0f;
		float kAmb = 1.0f;

		auto viewDir = sr::vec3(0.0f, 0.0f, 1.0f);

		auto lDir = glm::normalize(lightPosition - sr::vec3(-this->in_position.x, -this->in_position.y, this->in_position.z));

		auto reflected = 2.0f * glm::dot(-lDir, this->in_normal) * this->in_normal + lDir;

		float Idiffus = kDiff * glm::dot(lDir, this->in_normal);
		float IAmbient = kAmb * 0.05f;
		float ISepc = kSpec * std::pow(glm::dot(reflected, viewDir), 80.0f);

		float IOut = std::min(std::max(IAmbient, Idiffus + IAmbient + ISepc), 1.0f);

		this->out_color = sr::vec4(0.5f * (this->in_normal + sr::vec3(1.0f, 1.0f, 1.0f)), 1.0f);

		this->out_color = { IOut, IOut, IOut, 1.0f };
	}

	std::unique_ptr<sr::FragmentShader> clone() const override {
		return std::make_unique<TestFragmentShader>(*this);
	}

};

class TestGeometryShader : public sr::GeometryShader {
private:
	sr::vec3 lightPosition = { 100, 100, 100 };

protected:
	void main() {
		

		auto lightDir = lightPosition - glm::vec3(this->in_positions[0]);

		auto brightness = std::max(0.04f, glm::dot(glm::normalize(this->in_surfaceNormal), glm::normalize(lightDir)));

		sr::vec4 outColor = { brightness, 117.0f / 255.0f * brightness, 24.0f / 255.0f * brightness, 1.0f };

		this->out_colors = { outColor, outColor, outColor };

		this->out_positions = this->in_positions;
		this->out_normals = this->in_normals;
	}

	std::unique_ptr<sr::GeometryShader> clone() const override {
		return  std::make_unique<TestGeometryShader>(*this);
	}

};


glm::mat4 createRotationMatrixYAxis(float rad) {
	glm::mat4 mat{ 0.0f };

	float cos = std::cos(rad);
	float sin = std::sin(rad);

	// Column-major: mat[col][row]
	mat[0][0] = cos;
	mat[2][0] = sin;
	mat[1][1] = 1.0f;
	mat[0][2] = -sin;
	mat[2][2] = cos;
	mat[3][3] = 1.0f;

	return mat;
}


glm::mat4 createProjectionMatrix(float near, int width, int height) {
	glm::mat4 mat{ 0.0f };

	// Column-major: mat[col][row]
	mat[0][0] = float(height) / float(width);
	mat[1][1] = 1.0f;
	mat[2][2] = -1.0f;
	mat[3][2] = -2.0f * near;
	mat[2][3] = -1.0f;

	return mat;
}

std::vector<float> generateNormals(const std::vector<float>& positions,const std::vector<int>& indices) {
	std::vector<sr::vec3> normals;
	normals.reserve(positions.size() / 3);
	for (int i = 0; i < positions.size() / 3; ++i) normals.push_back({ 0,0,0 });

	// for every triangle...
	for (size_t tri = 0; tri < indices.size(); tri += 3) {
		size_t ind1 = indices[tri];
		size_t ind2 = indices[tri + 1];
		size_t ind3 = indices[tri + 2];

		sr::vec3 v1 = { positions[ind1 * 3], positions[ind1 * 3 + 1], positions[ind1 * 3 + 2] };
		sr::vec3 v2 = { positions[ind2 * 3], positions[ind2 * 3 + 1], positions[ind2 * 3 + 2] };
		sr::vec3 v3 = { positions[ind3 * 3], positions[ind3 * 3 + 1], positions[ind3 * 3 + 2] };

		auto d1 = v2 - v1;
		auto d2 = v3 - v1;

		auto n = glm::cross(d1, d2);

		normals[ind1] = normals[ind1] + n;
		normals[ind2] = normals[ind2] + n;
		normals[ind3] = normals[ind3] + n;

	}

	std::vector<float> retData;
	retData.reserve(positions.size());


	for (auto& normal : normals) {
		auto n = glm::normalize(normal);
		retData.push_back(n.x);
		retData.push_back(n.y);
		retData.push_back(n.z);
	}

	return retData;
}

int main(int argc, char* argv[]){



	auto w1 = std::make_shared<pw::PixelWindow>(640 , 360 , "SoftwareRenderer");
	auto surface = std::make_shared<sr::PixelWindowSurface>(w1);

	// Load OBJ Model

	std::filesystem::path modelPath = (argc > 1)
		? std::filesystem::path(argv[1])
		: (std::filesystem::path(SR_ASSETS_DIR) / "dragon.obj");

	auto model = sr::loadObj(modelPath.string());
	if (!model.has_value()) {
		std::cerr << "Failed to load model: " << modelPath << std::endl;
		return 1;
	}
	auto& [pos, ind] = model.value();

	std::vector<float> positions = {
			// Front
			-0.5f, 0.5f, 0.5f, // Front Top Left
			0.5f, 0.5f, 0.5f, // Front Top Right
			0.5f,-0.5f, 0.5f, // Front Bottom Right
			-0.5f,-0.5f, 0.5f, // Front Bottom Left

			// Back
			-0.5f, 0.5f,-0.5f, // Back Top Left
			0.5f, 0.5f,-0.5f, // Back Top  Right
			0.5f,-0.5f,-0.5f, // Back Bottom Right
			-0.5f,-0.5f,-0.5f // Back Bottom Left
	};

	std::vector<int> indices = {
			//0,1,2, 0,2,3, // Front
			2,1,0, 3,2,0,

			//1,5,6, 1,6,2, // Right
			6,5,1, 2,6,1,

			//5,4,7, 5,7,6, // Back
			7,4,5, 6,7,5,

			//4,0,3, 4,3,7, // Left
			3,0,4, 7,3,4,

			//4,5,1, 4,1,0, // Top
			1,5,4, 0,1,4,

			//3,2,6, 3,6,7 // Bottom
			6,2,3, 7,6,3
	};

	positions = pos;
	indices = ind;

	auto normals = generateNormals(positions, indices);

	sr::RenderPipeline pipeline;
	pipeline.setRenderSurface(surface);
	
	auto vao = pipeline.createBufferArray();
	pipeline.bindBufferArray(vao);

	auto positionBuffer = pipeline.bufferFloatData<3>(positions);
	pipeline.storeBufferInBufferArray(0, positionBuffer);

	auto normalBuffer = pipeline.bufferFloatData<3>(normals);
	pipeline.storeBufferInBufferArray(1, normalBuffer);

	auto indexBuffer = pipeline.createIndexBuffer(indices);
	pipeline.bindIndexBuffer(indexBuffer);

	auto vs = std::make_shared<TestVertexShader>();
	pipeline.bindVertexShader(vs);

	auto fs = std::make_shared<TestFragmentShader>();
	pipeline.bindFragmentShader(fs);

	auto gs = std::make_shared<TestGeometryShader>();
	pipeline.bindGeometryShader(gs);

	glm::mat4 projMat = createProjectionMatrix(0.5f, 640 , 360 );

	vs->setProjectionMatrix(projMat);

	w1->addResizeCallback([&](int w, int h) {
		glm::mat4 projMat = createProjectionMatrix(0.5f, w, h);
		vs->setProjectionMatrix(projMat);
	});

	std::cout << ind.size()/3 << std::endl;


	float rad = 3.141592f/6;

	int frameCount = 0;

	auto time = std::chrono::high_resolution_clock::now();
	while (w1->isActive()) {
		
		rad += 0.01f;
		//std::cout << rad << std::endl;

		auto transMat = createRotationMatrixYAxis(rad);
		vs->setTransformationMatrix(transMat);

		w1->makeCurrent();

		pipeline.beginFrame();
		
		pipeline.draw(sr::RenderMode::TRIANGLE, positions.size() / 3);

		pipeline.endFrame();

		frameCount++;

		w1->pollEvents();

		if (double(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now()- time).count()) > 1000) {
			time = std::chrono::high_resolution_clock::now();
			std::cout << "FPS: " << frameCount << std::endl;
			frameCount = 0;
		}
		
		
	}
	

	return 0;
}
