#pragma once
#include <array>
#include <optional>
#include <span>
#include "model/GeoModel.h"

namespace tacz::model::scope {
// Convex CCW polygons in NDC; a Window is their union, never a bounding circle.
using Polygon = std::vector<glm::dvec2>;
using Window = std::vector<Polygon>;
struct Stats { size_t triangles=0, intersecting=0, output=0; };
struct Cut {
    std::vector<Vertex> untouched, clipped; // quads; triangles repeat their last vertex
    std::vector<uint8_t> affected;
    Stats stats;
};
Polygon intersect(Polygon subject, Polygon const& convex);
Window difference(Polygon subject, Polygon const& convex);
Window projectQuads(std::span<Vertex const>, glm::mat4 const& clipFromLocal);
Polygon eyeBox(glm::vec3 ocularViewOrigin, glm::mat4 const& clipFromView, float progress);
Window intersect(Window const&, Polygon const& convex);
// Conservative group rejection. Near/w crossings always require triangle clipping.
bool disjoint(std::span<Vertex const>, glm::mat4 const&, Window const&);
// Positive-w and D3D [0,w] near/far clipping precede perspective division.
// Intersections interpolate local attributes with the homogeneous edge parameter.
Cut subtract(std::span<Vertex const> quads, glm::mat4 const& clipFromLocal, Window const&);
// One upload can contain independent draw ranges. Keep each range's original
// bone-local coordinates and origin: no baking/quantization of animated matrices.
struct Range {
    size_t group=0,first=0,count=0;
    glm::vec3 origin{0};
    bool operator==(Range const&) const = default;
};
struct Batch {
    std::vector<Vertex> vertices;
    std::vector<Range> ranges;
    void append(size_t group,std::span<Vertex const>,glm::vec3 origin);
};
// Zero tolerance. Even subpixel changes rebuild; no stale window can leak pixels.
bool reusable(Batch const&,Batch const&);
enum class Part { Physical, Body, Ocular, Ring, Hidden };
Part part(GeoModel const&, int bone);
Visit acogVisibility(Bone const&, Bone const*);
glm::mat4 aimInverse(GeoModel const& gun, GeoModel const& attachment,
    std::optional<std::array<float, 3>> const& mountOffset = std::nullopt);
} // namespace tacz::model::scope
