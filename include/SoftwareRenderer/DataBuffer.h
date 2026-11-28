#pragma once

#include <vector>
#include <cassert>

#include <glm/glm.hpp>

namespace sr {

	template<typename T, size_t layout>
	class DataBuffer {
	private:
		std::vector<T> data;
	public:
		DataBuffer() = default;
		DataBuffer(const std::vector<T>& data);

		glm::vec<static_cast<glm::length_t>(layout), T> getVertexAttribute(size_t index) const;

		size_t getAttributeCount() const;
	};

	template<size_t layout>
	using FloatDataBuffer = DataBuffer<float, layout>;

	template<size_t layout>
	using IntegerDataBuffer = DataBuffer<int, layout>;

	// Implementation

	template<typename T, size_t layout>
	DataBuffer<T, layout>::DataBuffer(const std::vector<T>& data) : data(data) {
		assert(data.size() % layout == 0);
		this->data.shrink_to_fit();
	}

	template<typename T, size_t layout>
	glm::vec<static_cast<glm::length_t>(layout), T> DataBuffer<T, layout>::getVertexAttribute(size_t index) const {
		size_t begin = index * layout;
		glm::vec<static_cast<glm::length_t>(layout), T> out{};
		for (size_t i = 0; i < layout; ++i) out[static_cast<glm::length_t>(i)] = this->data[begin + i];
		return out;
	}

	template<typename T, size_t layout>
	size_t DataBuffer<T, layout>::getAttributeCount() const {
		return this->data.size() / layout;
	}

}
