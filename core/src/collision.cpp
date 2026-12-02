#include "pugo/core/collision.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "pugo/core/math.hpp"

namespace pugo::core {
namespace {

// Two reference faces within this tolerance prefer the first body, so the
// choice never flickers between nearly equal axes.
constexpr double kAxisTolerance = 0.0001;

// Authored egg outline in millimeters (convex, counter-clockwise).
constexpr std::array<Vec2, 16> kEggMillimeters = {
    {
        {.x = 15.0, .y = 0.0},
        {.x = 13.8582, .y = 5.1013},
        {.x = 10.6066, .y = 9.2053},
        {.x = 5.7403, .y = 11.5957},
        {.x = 0.0, .y = 12.0},
        {.x = -5.7403, .y = 10.5774},
        {.x = -10.6066, .y = 7.7653},
        {.x = -13.8582, .y = 4.0831},
        {.x = -15.0, .y = 0.0},
        {.x = -13.8582, .y = -4.0831},
        {.x = -10.6066, .y = -7.7653},
        {.x = -5.7403, .y = -10.5774},
        {.x = 0.0, .y = -12.0},
        {.x = 5.7403, .y = -11.5957},
        {.x = 10.6066, .y = -9.2053},
        {.x = 13.8582, .y = -5.1013},
    },
};

Vec2 Normalized(Vec2 value) noexcept { return (1.0 / Length(value)) * value; }

// Outward normal of a counter-clockwise edge.
Vec2 EdgeNormal(Vec2 start, Vec2 end) noexcept {
  const Vec2 edge = end - start;
  return Normalized(Vec2{.x = edge.y, .y = -edge.x});
}

Hull ToWorld(const Hull& hull, Transform pose) noexcept {
  Hull world = hull;
  for (std::size_t index = 0; index < hull.count; ++index) {
    world.points[index] = Apply(pose, hull.points[index]);
    world.normals[index] = Rotate(pose.q, hull.normals[index]);
  }
  return world;
}

std::size_t NextIndex(const Hull& hull, std::size_t index) noexcept {
  return index + 1 == hull.count ? 0 : index + 1;
}

Manifold SinglePoint(Vec2 normal, ContactPoint contact,
                     double margin) noexcept {
  Manifold manifold;
  if (contact.separation > margin) {
    return manifold;
  }
  manifold.normal = normal;
  manifold.points[0] = contact;
  manifold.count = 1;
  return manifold;
}

Manifold Circles(const Hull& first, const Hull& second,
                 double margin) noexcept {
  const Vec2 offset = second.points[0] - first.points[0];
  const double distance = Length(offset);
  // Coincident centers fall back to a canonical axis rather than NaN.
  const Vec2 normal =
      distance > 0.0 ? (1.0 / distance) * offset : Vec2{.x = 1.0, .y = 0.0};
  const double separation = distance - first.radius - second.radius;
  const Vec2 point =
      first.points[0] + ((first.radius + (0.5 * separation)) * normal);
  return SinglePoint(
      normal, ContactPoint{.point = point, .separation = separation}, margin);
}

struct Segment {
  Vec2 start;
  Vec2 end;
};

Vec2 ClosestOnEdge(Segment edge, Vec2 target) noexcept {
  const Vec2 span = edge.end - edge.start;
  const double fraction =
      std::clamp(Dot(target - edge.start, span) / Dot(span, span), 0.0, 1.0);
  return edge.start + (fraction * span);
}

// Polygon (count >= 2) against a single point with radius.
Manifold PolygonCircle(const Hull& polygon, const Hull& circle,
                       double margin) noexcept {
  const Vec2 center = circle.points[0];
  if (polygon.count >= 3) {
    std::size_t best_face = 0;
    double best = Dot(polygon.normals[0], center - polygon.points[0]);
    for (std::size_t index = 1; index < polygon.count; ++index) {
      const double face =
          Dot(polygon.normals[index], center - polygon.points[index]);
      if (face > best) {
        best = face;
        best_face = index;
      }
    }
    if (best <= 0.0) {
      // Center inside the polygon core: push out along the shallowest face.
      const Vec2 normal = polygon.normals[best_face];
      const double separation = best - polygon.radius - circle.radius;
      return SinglePoint(
          normal,
          ContactPoint{
              .point = center - ((circle.radius + (0.5 * separation)) * normal),
              .separation = separation,
          },
          margin);
    }
  }
  const std::size_t edges = polygon.count == 2 ? 1 : polygon.count;
  Vec2 closest = ClosestOnEdge(
      Segment{.start = polygon.points[0], .end = polygon.points[1]}, center);
  for (std::size_t index = 1; index < edges; ++index) {
    const Vec2 candidate =
        ClosestOnEdge(Segment{.start = polygon.points[index],
                              .end = polygon.points[NextIndex(polygon, index)]},
                      center);
    if (Dot(center - candidate, center - candidate) <
        Dot(center - closest, center - closest)) {
      closest = candidate;
    }
  }
  const Vec2 offset = center - closest;
  const double distance = Length(offset);
  const Vec2 normal =
      distance > 0.0 ? (1.0 / distance) * offset : polygon.normals[0];
  const double separation = distance - polygon.radius - circle.radius;
  return SinglePoint(
      normal,
      ContactPoint{
          .point = closest + ((polygon.radius + (0.5 * separation)) * normal),
          .separation = separation,
      },
      margin);
}

struct Axis {
  std::size_t edge = 0;
  double separation = 0.0;
};

// Deepest separation of `other` along each face normal of `reference`.
Axis MaxSeparation(const Hull& reference, const Hull& other) noexcept {
  Axis best{.edge = 0, .separation = -1.0e300};
  for (std::size_t edge = 0; edge < reference.count; ++edge) {
    double deepest = 1.0e300;
    for (std::size_t index = 0; index < other.count; ++index) {
      deepest =
          std::min(deepest, Dot(reference.normals[edge],
                                other.points[index] - reference.points[edge]));
    }
    if (deepest > best.separation) {
      best = Axis{.edge = edge, .separation = deepest};
    }
  }
  return best;
}

struct ClipVertex {
  Vec2 point;
  bool valid = false;
};

// Keeps the part of segment (first, last) with dot(normal, p) - offset <= 0.
std::array<ClipVertex, 2> Clip(std::array<ClipVertex, 2> input, Vec2 normal,
                               double offset) noexcept {
  const double first_distance = Dot(normal, input[0].point) - offset;
  const double last_distance = Dot(normal, input[1].point) - offset;
  std::array<ClipVertex, 2> output{};
  std::size_t count = 0;
  if (first_distance <= 0.0) {
    output[count++] = input[0];
  }
  if (last_distance <= 0.0) {
    output[count++] = input[1];
  }
  if (first_distance * last_distance < 0.0) {
    const double fraction = first_distance / (first_distance - last_distance);
    output[count++] = ClipVertex{
        .point =
            input[0].point + (fraction * (input[1].point - input[0].point)),
        .valid = true,
    };
  }
  return output;
}

Manifold Polygons(const Hull& first, const Hull& second,
                  double margin) noexcept {
  const Axis axis_first = MaxSeparation(first, second);
  const Axis axis_second = MaxSeparation(second, first);
  const double total_radius = first.radius + second.radius;
  if (std::max(axis_first.separation, axis_second.separation) >
      total_radius + margin) {
    return Manifold{};
  }
  const bool flip =
      axis_second.separation > axis_first.separation + kAxisTolerance;
  const Hull& reference = flip ? second : first;
  const Hull& incident = flip ? first : second;
  const std::size_t edge = flip ? axis_second.edge : axis_first.edge;
  const Vec2 normal = reference.normals[edge];

  std::size_t incident_edge = 0;
  double most_opposed = Dot(normal, incident.normals[0]);
  for (std::size_t index = 1; index < incident.count; ++index) {
    const double alignment = Dot(normal, incident.normals[index]);
    if (alignment < most_opposed) {
      most_opposed = alignment;
      incident_edge = index;
    }
  }
  const Vec2 reference_start = reference.points[edge];
  const Vec2 reference_end = reference.points[NextIndex(reference, edge)];
  const Vec2 tangent = Normalized(reference_end - reference_start);
  std::array<ClipVertex, 2> segment = {
      {
          {.point = incident.points[incident_edge], .valid = true},
          {.point = incident.points[NextIndex(incident, incident_edge)],
           .valid = true},
      },
  };
  segment = Clip(segment, -tangent, -Dot(tangent, reference_start));
  segment = Clip(segment, tangent, Dot(tangent, reference_end));

  Manifold manifold;
  manifold.normal = flip ? -normal : normal;
  for (const ClipVertex& vertex : segment) {
    const double depth = Dot(normal, vertex.point - reference_start);
    const double separation = depth - total_radius;
    if (vertex.valid && separation <= margin) {
      const Vec2 midpoint =
          vertex.point -
          ((0.5 * (incident.radius + depth - reference.radius)) * normal);
      manifold.points[manifold.count++] =
          ContactPoint{.point = midpoint, .separation = separation};
    }
  }
  return manifold;
}

}  // namespace

Hull MakeCircle(double radius) noexcept {
  Hull hull;
  hull.count = 1;
  hull.radius = radius;
  return hull;
}

Hull MakeSegment(Vec2 first, Vec2 last, double radius) noexcept {
  Hull hull;
  hull.count = 2;
  hull.radius = radius;
  hull.points[0] = first;
  hull.points[1] = last;
  hull.normals[0] = EdgeNormal(first, last);
  hull.normals[1] = -hull.normals[0];
  return hull;
}

Hull MakePolygon(std::span<const Vec2> points, double radius) noexcept {
  Hull hull;
  hull.count = static_cast<std::uint8_t>(points.size());
  hull.radius = radius;
  std::ranges::copy(points, hull.points.begin());
  for (std::size_t index = 0; index < hull.count; ++index) {
    hull.normals[index] =
        EdgeNormal(hull.points[index], hull.points[NextIndex(hull, index)]);
  }
  return hull;
}

Hull MakeBox(double half_width, double half_height) noexcept {
  const std::array<Vec2, 4> corners = {
      {
          {.x = -half_width, .y = -half_height},
          {.x = half_width, .y = -half_height},
          {.x = half_width, .y = half_height},
          {.x = -half_width, .y = half_height},
      },
  };
  return MakePolygon(corners, 0.0);
}

Hull MakeEgg() noexcept {
  std::array<Vec2, 16> meters{};
  std::ranges::transform(kEggMillimeters, meters.begin(),
                         [](Vec2 point) { return 0.001 * point; });
  return MakePolygon(meters, 0.0);
}

MassProperties PolygonProperties(const Hull& hull) noexcept {
  // Triangle fan about points[0]: area, centroid, then the polar moment.
  const Vec2 origin = hull.points[0];
  double area = 0.0;
  Vec2 weighted;
  double moment = 0.0;
  for (std::size_t index = 1; index + 1 < hull.count; ++index) {
    const Vec2 edge_first = hull.points[index] - origin;
    const Vec2 edge_last = hull.points[index + 1] - origin;
    const double twice_area = Cross(edge_first, edge_last);
    area += 0.5 * twice_area;
    weighted = weighted + ((twice_area / 6.0) * (edge_first + edge_last));
    const double squares = Dot(edge_first, edge_first) +
                           Dot(edge_first, edge_last) +
                           Dot(edge_last, edge_last);
    moment += (twice_area / 12.0) * squares;
  }
  const Vec2 local_centroid = (1.0 / area) * weighted;
  // Parallel-axis shift from points[0] to the centroid.
  const double centered = moment - (area * Dot(local_centroid, local_centroid));
  return MassProperties{
      .area = area,
      .centroid = origin + local_centroid,
      .polar_moment = centered,
  };
}

Hull Shifted(const Hull& hull, Vec2 origin) noexcept {
  Hull result = hull;
  for (std::size_t index = 0; index < hull.count; ++index) {
    result.points[index] = hull.points[index] - origin;
  }
  return result;
}

Aabb WorldBounds(const Hull& hull, Transform pose) noexcept {
  const Vec2 first = Apply(pose, hull.points[0]);
  Aabb box{.lower = first, .upper = first};
  for (std::size_t index = 1; index < hull.count; ++index) {
    const Vec2 point = Apply(pose, hull.points[index]);
    box.lower = Vec2{.x = std::min(box.lower.x, point.x),
                     .y = std::min(box.lower.y, point.y)};
    box.upper = Vec2{.x = std::max(box.upper.x, point.x),
                     .y = std::max(box.upper.y, point.y)};
  }
  const Vec2 inflate{.x = hull.radius, .y = hull.radius};
  return Aabb{.lower = box.lower - inflate, .upper = box.upper + inflate};
}

bool Overlaps(const Aabb& lhs, const Aabb& rhs) noexcept {
  return lhs.lower.x <= rhs.upper.x && rhs.lower.x <= lhs.upper.x &&
         lhs.lower.y <= rhs.upper.y && rhs.lower.y <= lhs.upper.y;
}

Manifold Collide(const Hull& first, Transform first_pose, const Hull& second,
                 Transform second_pose, double margin) noexcept {
  const Hull world_first = ToWorld(first, first_pose);
  const Hull world_second = ToWorld(second, second_pose);
  if (world_first.count == 1 && world_second.count == 1) {
    return Circles(world_first, world_second, margin);
  }
  if (world_second.count == 1) {
    return PolygonCircle(world_first, world_second, margin);
  }
  if (world_first.count == 1) {
    Manifold manifold = PolygonCircle(world_second, world_first, margin);
    manifold.normal = -manifold.normal;
    return manifold;
  }
  return Polygons(world_first, world_second, margin);
}

}  // namespace pugo::core
