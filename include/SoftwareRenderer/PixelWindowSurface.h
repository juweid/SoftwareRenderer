#pragma once

#include <memory>
#include <utility>

#include <PixelWindow/PixelWindow.h>

#include "RenderSurface.h"

namespace sr {

	class PixelWindowSurface : public RenderSurface {
	private:
		std::shared_ptr<pw::PixelWindow> window;

	public:
		explicit PixelWindowSurface(std::shared_ptr<pw::PixelWindow> window)
			: window(std::move(window)) {}

		int getWidth() const override { return this->window->getWidth(); }
		int getHeight() const override { return this->window->getHeight(); }

		void setPixel(int x, int y, int color) override {
			this->window->setPixel(x, y, color);
		}

		void beginFrame() override { this->window->beginFrame(); }
		void setBackgroundColor(int color) override { this->window->setBackgroundColor(color); }
		void endFrame() override { this->window->endFrame(); }

		const std::shared_ptr<pw::PixelWindow>& getWindow() const { return this->window; }
	};

}

