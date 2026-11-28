#pragma once

#include <memory>

#include <glm/glm.hpp>

namespace sr{

	using vec2 = glm::vec2;
	using vec3 = glm::vec3;
	using vec4 = glm::vec4;

	class FragmentShader {
		friend class Renderer;
	protected:

		// in
		vec4 in_position;
		vec4 in_color;
		vec3 in_normal;

		// out
		vec4 out_color;

		virtual void main() = 0;
		virtual std::unique_ptr<FragmentShader> clone() const = 0;

		void reset();

	public:
		virtual ~FragmentShader() = default;

	};

}
