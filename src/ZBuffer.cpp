#include "SoftwareRenderer/ZBuffer.h"

#include <cassert>
#include <limits>

#include <iostream>

namespace sr {

	ZBuffer::ZBuffer(int width, int height) : width(width), height(height) {
		this->buffer = std::make_unique<std::atomic<float>[]>(size_t(width) * height);
		this->reset();
	}

	void ZBuffer::resize(int newWidth, int newHeight) {
		this->width = newWidth;
		this->height = newHeight;
		this->buffer = std::make_unique<std::atomic<float>[]>(size_t(newWidth) * newHeight);
		this->reset();
	}

	float ZBuffer::get(int x, int y) const {
		assert(this->buffer != nullptr);
		assert(!(x < 0 || x >= this->width || y < 0 || y >= this->height));
		return this->buffer[size_t(y) * this->width + x].load(std::memory_order_relaxed);
	}

	void ZBuffer::set(int x, int y, float value) {
		assert(this->buffer != nullptr);
		assert(!(x < 0 || x >= this->width || y < 0 || y >= this->height));
		this->buffer[size_t(y) * this->width + x].store(value, std::memory_order_relaxed);
	}

	void ZBuffer::reset() {
		int pixelCount = this->width * this->height;
		for (int i = 0; i < pixelCount; ++i) {
			this->buffer[i].store(std::numeric_limits<float>::infinity(), std::memory_order_relaxed);
		}
	}

	int ZBuffer::getWidth() const {
		return this->width;
	}

	int ZBuffer::getHeight() const {
		return this->height;
	}

}

