#include "SoftwareRenderer/ZBuffer.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <limits>

namespace sr {

	ZBuffer::ZBuffer(int width, int height) : width(width), height(height) {
		this->buffer = std::make_unique<float[]>(size_t(width) * height);
		this->reset();
	}

	void ZBuffer::resize(int newWidth, int newHeight) {
		this->width = newWidth;
		this->height = newHeight;
		this->buffer = std::make_unique<float[]>(size_t(newWidth) * newHeight);
		this->reset();
	}

	float ZBuffer::get(int x, int y) const {
		assert(this->buffer != nullptr);
		assert(!(x < 0 || x >= this->width || y < 0 || y >= this->height));
#if defined(__cpp_lib_atomic_ref)
		return std::atomic_ref<float>(this->buffer[size_t(y) * this->width + x]).load(std::memory_order_relaxed);
#else
		return this->buffer[size_t(y) * this->width + x];
#endif
	}

	void ZBuffer::set(int x, int y, float value) {
		assert(this->buffer != nullptr);
		assert(!(x < 0 || x >= this->width || y < 0 || y >= this->height));
#if defined(__cpp_lib_atomic_ref)
		std::atomic_ref<float>(this->buffer[size_t(y) * this->width + x]).store(value, std::memory_order_relaxed);
#else
		this->buffer[size_t(y) * this->width + x] = value;
#endif
	}

	void ZBuffer::reset() {
		const size_t pixelCount = size_t(this->width) * size_t(this->height);
		std::fill_n(this->buffer.get(), pixelCount, std::numeric_limits<float>::infinity());
	}

	int ZBuffer::getWidth() const {
		return this->width;
	}

	int ZBuffer::getHeight() const {
		return this->height;
	}

}

