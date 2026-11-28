#include "SoftwareRenderer/ModelLoader.h"

#include <cmath>
#include <exception>
#include <fstream>

namespace sr {

	namespace {

		bool parseFloatToken(const std::string& token, float& out) {
			try {
				size_t consumed = 0;
				out = std::stof(token, &consumed);
				return consumed == token.size() && std::isfinite(out);
			}
			catch (const std::exception&) {
				return false;
			}
		}

		bool parseFaceVertexIndex(const std::string& token, size_t currentVertexCount, int& out) {
			const auto slashPos = token.find('/');
			const std::string indexStr = (slashPos == std::string::npos) ? token : token.substr(0, slashPos);
			if (indexStr.empty()) return false;

			try {
				size_t consumed = 0;
				const int rawIndex = std::stoi(indexStr, &consumed);
				if (consumed != indexStr.size() || rawIndex == 0) return false;
				out = (rawIndex > 0) ? (rawIndex - 1) : (static_cast<int>(currentVertexCount) + rawIndex);
				return true;
			}
			catch (const std::exception&) {
				return false;
			}
		}

	} // namespace

	void normalize(std::vector<float>& data) {
		float biggest = 0.0f;
		for (auto x : data)
			if (std::abs(x) > biggest) biggest = std::abs(x);
		if (biggest == 0.0f) return;
		for (auto& x : data) x /= biggest;
	}

	std::vector<std::string> splitLineObj(const std::string& line) {
		size_t index = 0;
		size_t next = 0;

		std::vector<std::string> subStrings;
		auto isSpace = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };

		while (index < line.size()) {
			if (isSpace(line[index])) {
				if (index != next) subStrings.push_back(line.substr(next, index - next));
				while (index != line.size() && isSpace(line[index])) index++;
				next = index;
			}
			else {
				index++;
			}
		}

		if (index != next) subStrings.push_back(line.substr(next, index - next));
		return subStrings;
	}

	std::optional<Model3D> loadObj(const std::string& path) {
		Model3D modelData = std::make_tuple<std::vector<float>, std::vector<int>>({}, {});
		auto& [positions, indices] = modelData;

		std::ifstream input;
		input.open(path);
		if (!input.is_open()) return {};

		std::string line;
		while (std::getline(input, line)) {
			auto split = splitLineObj(line);
			//std::cout << line << std::endl;
			if (split.size() > 1) {
				if (split[0].compare("v") == 0) {
					if (split.size() != 4)
						return {}; // File corrupt
					float x = 0.0f, y = 0.0f, z = 0.0f;
					if (!parseFloatToken(split[1], x) || !parseFloatToken(split[2], y) || !parseFloatToken(split[3], z))
						return {};
					positions.push_back(x);
					positions.push_back(y);
					positions.push_back(z);
				}
				else if (split[0].compare("f") == 0) {
					if (split.size() != 4)
						return {}; // File corrupt
					const size_t currentVertexCount = positions.size() / 3;
					int i0 = 0, i1 = 0, i2 = 0;
					if (!parseFaceVertexIndex(split[1], currentVertexCount, i0) ||
						!parseFaceVertexIndex(split[2], currentVertexCount, i1) ||
						!parseFaceVertexIndex(split[3], currentVertexCount, i2))
						return {};
					indices.push_back(i0);
					indices.push_back(i1);
					indices.push_back(i2);
				}
			}
		}


		input.close();

		const size_t vertexCount = positions.size() / 3;
		for (int idx : indices) {
			if (idx < 0 || static_cast<size_t>(idx) >= vertexCount)
				return {};
		}

		normalize(positions);

		//for (auto x : indices) std::cout << x << std::endl;

		return modelData;
	}

}
