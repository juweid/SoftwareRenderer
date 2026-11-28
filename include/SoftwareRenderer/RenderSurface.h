#pragma once

#include <algorithm>
#include <vector>

namespace sr {

	class RenderSurface {
	public:
		virtual ~RenderSurface() = default;

		virtual int getWidth() const = 0;
		virtual int getHeight() const = 0;

		virtual void setPixel(int x, int y, int color) = 0;
		virtual void beginFrame() = 0;
		virtual void setBackgroundColor(int color) = 0;
		virtual void endFrame() = 0;
	};

	class MemoryRenderSurface : public RenderSurface {
	private:
		int width = 0;
		int height = 0;
		std::vector<int> pixels;

	public:
		MemoryRenderSurface(int width, int height)
			: width(width), height(height), pixels(static_cast<size_t>(width) * static_cast<size_t>(height), 0) {}

		int getWidth() const override { return this->width; }
		int getHeight() const override { return this->height; }

		void resize(int newWidth, int newHeight) {
			this->width = newWidth;
			this->height = newHeight;
			this->pixels.assign(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight), 0);
		}

		void setPixel(int x, int y, int color) override {
			if (x < 0 || x >= this->width || y < 0 || y >= this->height) return;
			this->pixels[static_cast<size_t>(y) * static_cast<size_t>(this->width) + static_cast<size_t>(x)] = color;
		}

		int getPixel(int x, int y) const {
			if (x < 0 || x >= this->width || y < 0 || y >= this->height) return 0;
			return this->pixels[static_cast<size_t>(y) * static_cast<size_t>(this->width) + static_cast<size_t>(x)];
		}

		const std::vector<int>& getPixels() const { return this->pixels; }

		void beginFrame() override {}

		void setBackgroundColor(int color) override {
			std::fill(this->pixels.begin(), this->pixels.end(), color);
		}

		void endFrame() override {}
	};

}

