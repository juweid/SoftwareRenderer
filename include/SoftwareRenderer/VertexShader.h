#pragma once

#include <memory>

#include <glm/glm.hpp>

#include "BufferArray.h"
#include "BufferManager.h"

namespace sr {

	using vec2 = glm::vec2;
	using vec3 = glm::vec3;
	using vec4 = glm::vec4;

	class VertexShader {
		friend class RenderPipeline;
	private:
		BufferArray bufferArray;
		std::weak_ptr<BufferManager> bufferManager;

	protected:

		size_t vertexID = 0;

		vec4 out_position;
		vec4 out_color;
		vec3 out_normal;

		virtual void main() = 0;
		
		void reset();

		template<size_t layout>
		glm::vec<static_cast<glm::length_t>(layout), float> getVertexAttribute(int index);
	public:
		virtual ~VertexShader() = default;
	};

	// TODO Boundchecking
	template<size_t layout>
	glm::vec<static_cast<glm::length_t>(layout), float> VertexShader::getVertexAttribute(int index) {
		auto bm = this->bufferManager.lock();
		if (bm == nullptr) return glm::vec<static_cast<glm::length_t>(layout), float>{};
		
		auto bufferID = bufferArray.getBufferID(index);
		const FloatDataBuffer<layout>& floatBuffer = bm->getBuffer<layout>(bufferID);

		
		return floatBuffer.getVertexAttribute(this->vertexID);
	}

}
