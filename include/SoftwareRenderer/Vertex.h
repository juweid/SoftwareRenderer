#pragma once

#include <glm/glm.hpp>

namespace sr {

	class Vertex {
	public:
		glm::vec4 position;
		glm::vec4 color;
		glm::vec3 normal;

		const glm::vec4& getPosition() const;
		const glm::vec4& getColor() const;
		const glm::vec3& getNormal() const;

		friend Vertex operator+(const Vertex& v1, const Vertex& v2);
		friend Vertex operator-(const Vertex& v1, const Vertex& v2);
		friend Vertex operator-(const Vertex& v);
		friend Vertex operator*(float scalar, const Vertex& v);
	};


}
