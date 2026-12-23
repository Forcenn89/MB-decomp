#include "../x_model.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <utility>

using namespace magebros::vulkan;
using Vec3 = std::array<float, 3>;

bool Near(const Vec3& a, const Vec3& b) {
    for (unsigned c = 0; c < 3; ++c) if (std::fabs(a[c] - b[c]) > 0.00001f) return false;
    return true;
}

void Face(Model& model, std::vector<Vec3> points, Vec3 normal, unsigned material = 0) {
    ModelFace face;
    face.material = material;
    const auto normalIndex = static_cast<std::uint32_t>(model.normals.size());
    model.normals.push_back(normal);
    for (const auto& point : points) {
        face.positionIndices.push_back(static_cast<std::uint32_t>(model.positions.size()));
        face.normalIndices.push_back(normalIndex);
        model.positions.push_back(point);
    }
    model.faces.push_back(std::move(face));
}

RenderModel Build(const Model& model) {
    RenderModel built;
    std::string error;
    if (!BuildRenderModel(model, built, error)) throw std::runtime_error(error);
    for (const auto& vertex : built.vertices) {
        double length = 0;
        for (float component : vertex.normal) {
            assert(std::isfinite(component));
            length += component * component;
        }
        assert(std::fabs(length - 1) < 0.00001);
    }
    // Smoothing must preserve every triangle position, winding and material.
    std::size_t index = 0;
    for (const auto& face : model.faces) {
        const auto& material = model.materials[face.material];
        for (std::size_t i = 1; i + 1 < face.positionIndices.size(); ++i) {
            for (auto corner : {std::size_t(0), i, i + 1}) {
                const auto& vertex = built.vertices.at(built.indices.at(index++));
                assert(vertex.position == model.positions.at(face.positionIndices[corner]));
                assert(vertex.diffuse == material.diffuse && vertex.emissive == material.emissive);
            }
        }
    }
    assert(index == built.indices.size());
    return built;
}

void CheckCube() {
    const std::vector<std::vector<Vec3>> faces{
        {{-1,-1,-1},{-1,1,-1},{1,1,-1},{1,-1,-1}},
        {{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}},
        {{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1}},
        {{-1,1,-1},{-1,1,1},{1,1,1},{1,1,-1}},
        {{-1,-1,-1},{-1,-1,1},{-1,1,1},{-1,1,-1}},
        {{1,-1,-1},{1,1,-1},{1,1,1},{1,-1,1}}
    };
    const std::array<Vec3,6> normals{{{0,0,-1},{0,0,1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}}};
    for (unsigned diagonal = 0; diagonal < 2; ++diagonal) {
        Model model;
        for (unsigned face = 0; face < faces.size(); ++face) {
            ModelMaterial material;
            material.diffuse = {{float(face) / 6, 0.3f, 0.5f, 1}};
            material.emissive = {{0.1f, float(face) / 12, 0}};
            model.materials.push_back(material);
            auto points = faces[face];
            std::rotate(points.begin(), points.begin() + diagonal, points.end());
            Face(model, points, normals[face], face);
        }
        const auto built = Build(model);
        assert(built.vertices.size() == 24 && built.indices.size() == 36);
        for (const auto& vertex : built.vertices) {
            Vec3 expected = vertex.position;
            for (auto& component : expected) component /= std::sqrt(3.0f);
            assert(Near(vertex.normal, expected));
        }
    }
}

void CheckSeparateSurfaces() {
    Model model;
    model.materials.resize(2);
    model.materials[1].diffuse[0] = 1;
    // Coincident points alone must not join different surface components.
    Face(model, {{0,0,0},{1,0,0},{0,1,0}}, {0,0,1});
    Face(model, {{0,0,0},{0,0,1},{0,-1,0}}, {1,0,0}, 1);
    auto built = Build(model);
    for (const auto& vertex : built.vertices)
        assert(Near(vertex.normal, vertex.diffuse[0] ? Vec3{1,0,0} : Vec3{0,0,1}));
    // Preserve both sides of thin, double-sided geometry.
    model = {};
    model.materials.resize(1);
    Face(model, {{0,0,0},{1,0,0},{0,1,0}}, {0,0,1});
    Face(model, {{0,1,0},{1,0,0},{0,0,0}}, {0,0,-1});
    built = Build(model);
    for (unsigned i = 0; i < 3; ++i) {
        assert(Near(built.vertices[built.indices[i]].normal, {0,0,1}));
        assert(Near(built.vertices[built.indices[3+i]].normal, {0,0,-1}));
    }
    // Degenerate geometry must not introduce NaN normals.
    model = {};
    model.materials.resize(1);
    Face(model, {{0,0,0},{0,0,0},{0,0,0}}, {0,0,2});
    built = Build(model);
    for (const auto& vertex : built.vertices) assert(Near(vertex.normal, {0,0,1}));
}

float Brightness(const Vec3& normal) {
    // Same directional light and ambient term as level.frag.
    return std::min(1.0f, 0.2980392f + std::max(0.0f,
        (normal[0] + normal[1] - normal[2] * 0.5f) / 1.5f));
}

void CheckOriginalModels() {
    unsigned models = 0, showcase = 0;
    for (const auto& entry : std::filesystem::directory_iterator("baseline_stage1/assets/directx_models")) {
        if (entry.path().extension() != ".x") continue;
        std::ifstream input(entry.path(), std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(input), {}};
        Model source;
        std::string error;
        if (!ParseTextModel(bytes, source, error)) throw std::runtime_error(entry.path().string() + ": " + error);
        const auto built = Build(source);
        ++models;
        const auto filename = entry.path().filename().string();
        if (filename != "RT_RCDATA_502_0409.x" && filename != "RT_RCDATA_368_0409.x" &&
            filename != "RT_RCDATA_475_0409.x" && filename != "RT_RCDATA_396_0409.x") continue;
        unsigned varyingNormals = 0, varyingLight = 0;
        for (std::size_t i = 0; i < built.indices.size(); i += 3) {
            const auto& a = built.vertices[built.indices[i]].normal;
            const auto& b = built.vertices[built.indices[i+1]].normal;
            const auto& c = built.vertices[built.indices[i+2]].normal;
            if (!Near(a,b) || !Near(a,c)) ++varyingNormals;
            const auto low = std::min({Brightness(a),Brightness(b),Brightness(c)});
            const auto high = std::max({Brightness(a),Brightness(b),Brightness(c)});
            if (high - low > 0.01f) ++varyingLight;
        }
        assert(varyingNormals >= 16 && varyingLight >= 8);
        std::cout << filename << ": " << varyingNormals << " smooth triangles, "
                  << varyingLight << " triangles with a lighting gradient\n";
        ++showcase;
    }
    assert(models > 100 && showcase == 4);
    std::cout << "PASS: smooth unit normals on " << models
              << " original models; geometry/materials preserved; exporter seams, diagonal invariance, separate surfaces and degenerates\n";
}

int main() {
    CheckCube();
    CheckSeparateSurfaces();
    CheckOriginalModels();
}
