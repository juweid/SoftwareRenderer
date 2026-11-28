#pragma once

#include "DataBuffer.h"

namespace sr {

	class RenderPipeline;

	class BufferManager {
		friend class RenderPipeline;
	private:
		std::vector<FloatDataBuffer<2>> buffer2f;
		std::vector<FloatDataBuffer<3>> buffer3f;
		std::vector<FloatDataBuffer<4>> buffer4f;
		// Add more buffers if necessary
	public:

		BufferManager() = default;

		template<size_t layout>
		const FloatDataBuffer<layout>& getBuffer(int bufferID) const;
	};

	template<size_t layout>
	const FloatDataBuffer<layout>& BufferManager::getBuffer(int bufferID) const {
		if constexpr (layout == 2) {
			return this->buffer2f[bufferID];
		}
		else if constexpr (layout == 3) {
			return this->buffer3f[bufferID];
		}
		else if constexpr (layout == 4) {
			return this->buffer4f[bufferID];
		}
		else {
			static_assert(layout == 2 || layout == 3 || layout == 4, "Unsupported FloatDataBuffer layout");
		}
	}

}
