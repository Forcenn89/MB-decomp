#include "x_model.hpp"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <unordered_map>
#include <utility>

namespace magebros::vulkan {
namespace {

constexpr std::size_t kMaxInputBytes = 16u * 1024u * 1024u;
constexpr std::uint32_t kMaxElements = 1000000u;
constexpr std::size_t kMaxCorners = 6000000u;

class Parser {
public:
    explicit Parser(std::string_view input) : input_(input) {}

    Model Parse() {
        if (input_.size() > kMaxInputBytes) Fail("model exceeds the size limit");
        while (!input_.empty() && input_.back() == '\0') input_.remove_suffix(1);
        constexpr std::string_view header = "xof 0303txt 0032";
        if (input_.substr(0, header.size()) != header)
            Fail("expected text xof 0303txt 0032");
        position_ = header.size();
        if (Take() != "Header") Fail("missing Header block");
        Expect("{");
        (void)UInt(); (void)UInt(); (void)UInt();
        Expect("}");
        if (Take() != "Mesh") Fail("missing Mesh block");
        Model result;
        auto next = Take();
        if (next != "{") {
            result.name.assign(next.data(), next.size());
            Expect("{");
        }
        const auto positionCount = Count("positions");
        result.positions.reserve(positionCount);
        for (std::uint32_t i = 0; i < positionCount; ++i)
            result.positions.push_back(Vector3());
        const auto faceCount = Count("faces");
        result.faces.resize(faceCount);
        for (auto& face : result.faces) face.positionIndices = Indices("face corners");

        bool haveNormals = false;
        bool haveMaterials = false;
        for (;;) {
            const auto block = Take();
            if (block == "}") break;
            if (block == "MeshNormals" && !haveNormals) {
                ReadNormals(result);
                haveNormals = true;
            } else if (block == "MeshMaterialList" && !haveMaterials) {
                ReadMaterials(result);
                haveMaterials = true;
            } else {
                Fail("unsupported or duplicate mesh block");
            }
        }
        if (!haveNormals || !haveMaterials) Fail("missing mesh normals or materials");
        if (!Take().empty()) Fail("unexpected data after mesh");
        Validate(result);
        return result;
    }

private:
    [[noreturn]] void Fail(const char* message) const {
        throw std::runtime_error(std::string(message) + " at byte " + std::to_string(position_));
    }

    std::string_view Take() {
        while (position_ < input_.size()) {
            const char c = input_[position_];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != ';' && c != ',') break;
            ++position_;
        }
        if (position_ == input_.size()) return {};
        const std::size_t begin = position_++;
        if (input_[begin] == '{' || input_[begin] == '}') return input_.substr(begin, 1);
        while (position_ < input_.size()) {
            const char c = input_[position_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';' ||
                c == ',' || c == '{' || c == '}') break;
            ++position_;
        }
        return input_.substr(begin, position_ - begin);
    }

    void Expect(std::string_view expected) {
        if (Take() != expected) Fail("unexpected token");
    }

    std::uint32_t UInt() {
        const auto token = Take();
        if (token.empty()) Fail("missing unsigned integer");
        std::uint32_t result = 0;
        const auto parsed = std::from_chars(token.data(), token.data() + token.size(), result);
        if (parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size())
            Fail("invalid unsigned integer");
        return result;
    }

    std::uint32_t Count(const char* what) {
        const auto value = UInt();
        if (value > kMaxElements) Fail(what);
        return value;
    }

    float Float() {
        const auto token = Take();
        if (token.empty()) Fail("missing float");
        float result = 0;
        const auto parsed = std::from_chars(token.data(), token.data() + token.size(), result,
                                             std::chars_format::general);
        if (parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size() ||
            !std::isfinite(result)) Fail("invalid float");
        return result;
    }

    std::array<float, 3> Vector3() { return {Float(), Float(), Float()}; }

    std::vector<std::uint32_t> Indices(const char* what) {
        const auto size = Count(what);
        if (size < 3 || totalCorners_ > kMaxCorners - size) Fail("invalid number of face corners");
        totalCorners_ += size;
        std::vector<std::uint32_t> values;
        values.reserve(size);
        for (std::uint32_t i = 0; i < size; ++i) values.push_back(UInt());
        return values;
    }

    void ReadNormals(Model& result) {
        Expect("{");
        const auto count = Count("normals");
        result.normals.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) result.normals.push_back(Vector3());
        if (Count("normal faces") != result.faces.size()) Fail("normal face count differs from mesh");
        for (auto& face : result.faces) face.normalIndices = Indices("normal corners");
        Expect("}");
    }

    void ReadMaterials(Model& result) {
        Expect("{");
        const auto count = Count("materials");
        const auto faces = Count("material faces");
        if (!count || faces != result.faces.size()) Fail("invalid material or material face count");
        for (auto& face : result.faces) face.material = UInt();
        result.materials.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            if (Take() != "Material") Fail("expected Material");
            ModelMaterial material;
            auto next = Take();
            if (next != "{") {
                material.name.assign(next.data(), next.size());
                Expect("{");
            }
            material.diffuse = {Float(), Float(), Float(), Float()};
            material.power = Float();
            material.specular = Vector3();
            material.emissive = Vector3();
            Expect("}");
            result.materials.push_back(std::move(material));
        }
        Expect("}");
    }

    void Validate(const Model& result) {
        if (result.positions.empty() || result.normals.empty() || result.faces.empty())
            Fail("empty mesh");
        for (const auto& face : result.faces) {
            if (face.positionIndices.size() != face.normalIndices.size())
                Fail("face and normal corner counts differ");
            if (face.material >= result.materials.size()) Fail("material index out of range");
            for (auto index : face.positionIndices)
                if (index >= result.positions.size()) Fail("position index out of range");
            for (auto index : face.normalIndices)
                if (index >= result.normals.size()) Fail("normal index out of range");
        }
    }

    std::string_view input_;
    std::size_t position_ = 0;
    std::size_t totalCorners_ = 0;
};

struct VertexKey {
    std::uint32_t position;
    std::uint32_t normal;
    std::uint32_t material;
    bool operator==(const VertexKey& other) const noexcept {
        return position == other.position && normal == other.normal && material == other.material;
    }
};
struct VertexHash {
    std::size_t operator()(const VertexKey& key) const noexcept {
        std::size_t hash = key.position;
        hash = hash * 16777619u ^ key.normal;
        return hash * 16777619u ^ key.material;
    }
};

struct PositionHash {
    std::size_t operator()(const std::array<float, 3>& p) const noexcept {
        std::size_t hash = 0;
        for (float value : p) hash = hash * 16777619u ^ std::hash<float>{}(value);
        return hash;
    }
};

// Smooth connected surfaces, including vertices duplicated at normal/material
// seams by the .x exporter. Angle weights avoid a visible bias from the chosen
// triangle diagonals. Neither the mesh topology nor its materials are changed.
void SmoothModelNormals(RenderModel& model) {
    struct Sum {
        std::array<double, 3> normal{};
        double weight = 0;
    };
    struct Edge {
        std::array<std::uint32_t, 2> first{}, second{};
        std::array<double, 3> firstNormal{}, secondNormal{};
        unsigned count = 0;
    };
    const auto dot = [](const auto& a, const auto& b) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    };
    const auto difference = [](const auto& a, const auto& b) {
        return std::array<double, 3>{{double(a[0]) - b[0], double(a[1]) - b[1], double(a[2]) - b[2]}};
    };
    const auto count = model.vertices.size();
    std::vector<std::uint32_t> parent(count), position(count);
    std::vector<unsigned char> rank(count);
    std::vector<Sum> sums(count);
    std::unordered_map<std::array<float, 3>, std::uint32_t, PositionHash> positions;
    positions.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        parent[i] = i;
        position[i] = positions.emplace(model.vertices[i].position,
            static_cast<std::uint32_t>(positions.size())).first->second;
    }
    const auto root = [&](std::uint32_t index) {
        while (parent[index] != index) {
            parent[index] = parent[parent[index]];
            index = parent[index];
        }
        return index;
    };
    const auto join = [&](std::uint32_t a, std::uint32_t b) {
        a = root(a); b = root(b);
        if (a == b) return;
        if (rank[a] < rank[b]) std::swap(a, b);
        parent[b] = a;
        if (rank[a] == rank[b]) ++rank[a];
    };
    std::unordered_map<std::uint64_t, Edge> edges;
    edges.reserve(model.indices.size() / 2);
    for (std::size_t i = 0; i < model.indices.size(); i += 3) {
        const std::array<std::uint32_t, 3> corners{{model.indices[i], model.indices[i + 1], model.indices[i + 2]}};
        const auto& p0 = model.vertices[corners[0]].position;
        const auto a = difference(model.vertices[corners[1]].position, p0);
        const auto b = difference(model.vertices[corners[2]].position, p0);
        std::array<double, 3> normal{{a[1] * b[2] - a[2] * b[1],
                                    a[2] * b[0] - a[0] * b[2],
                                    a[0] * b[1] - a[1] * b[0]}};
        const double area = std::sqrt(dot(normal, normal));
        if (!(area > 0) || !std::isfinite(area)) continue;
        for (auto& component : normal) component /= area;
        // Keep the source's lighting orientation for mirrored/inverted meshes.
        double orientation = 0;
        for (auto corner : corners) orientation += dot(normal, model.vertices[corner].normal);
        if (orientation < 0) for (auto& component : normal) component = -component;
        for (unsigned corner = 0; corner < 3; ++corner) {
            const auto vertex = corners[corner];
            const auto next = corners[(corner + 1) % 3];
            const auto previous = corners[(corner + 2) % 3];
            const auto u = difference(model.vertices[next].position, model.vertices[vertex].position);
            const auto v = difference(model.vertices[previous].position, model.vertices[vertex].position);
            const double angle = std::atan2(area, dot(u, v));
            for (unsigned c = 0; c < 3; ++c) sums[vertex].normal[c] += normal[c] * angle;
            sums[vertex].weight += angle;
            auto first = vertex, second = next;
            if (position[first] > position[second]) std::swap(first, second);
            const auto key = (std::uint64_t(position[first]) << 32) | position[second];
            auto& edge = edges[key];
            if (edge.count == 0) { edge.first = {{first, second}}; edge.firstNormal = normal; }
            else if (edge.count == 1) { edge.second = {{first, second}}; edge.secondNormal = normal; }
            ++edge.count;
        }
    }
    for (const auto& entry : edges) {
        const auto& edge = entry.second;
        // Do not blend unrelated shells touching at one point, non-manifold
        // edges or the opposite sides of a two-sided surface.
        if (edge.count != 2 || dot(edge.firstNormal, edge.secondNormal) < -0.99999) continue;
        join(edge.first[0], edge.second[0]);
        join(edge.first[1], edge.second[1]);
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto group = root(i);
        if (group == i) continue;
        for (unsigned c = 0; c < 3; ++c) sums[group].normal[c] += sums[i].normal[c];
        sums[group].weight += sums[i].weight;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto& sum = sums[root(i)];
        const double length = std::sqrt(dot(sum.normal, sum.normal));
        auto& normal = model.vertices[i].normal;
        if (length > sum.weight * 0.000001) {
            for (unsigned c = 0; c < 3; ++c) normal[c] = static_cast<float>(sum.normal[c] / length);
        } else {
            const double fallback = std::sqrt(double(normal[0]) * normal[0] +
                double(normal[1]) * normal[1] + double(normal[2]) * normal[2]);
            if (fallback > 0 && std::isfinite(fallback))
                for (auto& component : normal) component = static_cast<float>(component / fallback);
            else normal = {{0, 0, 1}};
        }
    }
}

} // namespace

bool ParseTextModel(std::string_view input, Model& model, std::string& error) {
    try {
        Model parsed = Parser(input).Parse();
        model = std::move(parsed);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

bool BuildRenderModel(const Model& model, RenderModel& result, std::string& error) {
    try {
        RenderModel built;
        std::unordered_map<VertexKey, std::uint32_t, VertexHash> unique;
        for (const auto& face : model.faces) {
            const auto size = face.positionIndices.size();
            if (size < 3 || face.normalIndices.size() != size || face.material >= model.materials.size() ||
                size - 2 > kMaxCorners / 3 || built.indices.size() > kMaxCorners - (size - 2) * 3)
                throw std::runtime_error("Invalid face or too many triangle indices");
            std::vector<std::uint32_t> corners;
            corners.reserve(size);
            for (std::size_t i = 0; i < size; ++i) {
                const VertexKey key{face.positionIndices[i], face.normalIndices[i], face.material};
                if (key.position >= model.positions.size() || key.normal >= model.normals.size())
                    throw std::runtime_error("Invalid vertex or normal index");
                auto it = unique.find(key);
                if (it == unique.end()) {
                    if (built.vertices.size() >= (std::numeric_limits<std::uint32_t>::max)())
                        throw std::runtime_error("Too many render vertices");
                    const auto index = static_cast<std::uint32_t>(built.vertices.size());
                    const auto& material = model.materials[key.material];
                    built.vertices.push_back({model.positions[key.position], model.normals[key.normal],
                                              material.diffuse, material.emissive});
                    it = unique.emplace(key, index).first;
                }
                corners.push_back(it->second);
            }
            for (std::size_t i = 1; i + 1 < size; ++i) {
                built.indices.push_back(corners[0]);
                built.indices.push_back(corners[i]);
                built.indices.push_back(corners[i + 1]);
            }
        }
        if (built.indices.empty()) throw std::runtime_error("Model has no triangles");
        SmoothModelNormals(built);
        result = std::move(built);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

} // namespace magebros::vulkan
