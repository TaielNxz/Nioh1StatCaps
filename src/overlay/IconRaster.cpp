#include "overlay/IconRaster.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace nioh::statcaps::overlay {

namespace {

// Icons are described on a 24 x 24 grid.
constexpr float GridSize = 24.0f;
constexpr int SamplesPerAxis = 8;

struct Point {
    float x;
    float y;
};

struct Shape {
    enum class Kind { Ellipse, RoundedBox, Polygon };

    Kind kind;
    bool erases = false;
    Point min{};
    Point max{};
    float radius = 0.0f;
    std::vector<Point> points;

    bool contains(Point point) const noexcept;
};

using Shapes = std::vector<Shape>;

bool polygonContains(const std::vector<Point>& points, Point point) noexcept {
    bool isInside = false;
    for (std::size_t index = 0u, previous = points.size() - 1u; index < points.size(); previous = index++) {
        const Point a = points[index];
        const Point b = points[previous];
        if ((a.y > point.y) != (b.y > point.y) &&
            point.x < (b.x - a.x) * (point.y - a.y) / (b.y - a.y) + a.x) {
            isInside = !isInside;
        }
    }
    return isInside;
}

bool Shape::contains(Point point) const noexcept {
    if (kind == Kind::Polygon) {
        return polygonContains(points, point);
    }
    if (point.x < min.x || point.x > max.x || point.y < min.y || point.y > max.y) {
        return false;
    }
    if (kind == Kind::Ellipse) {
        const float dx = (2.0f * point.x - min.x - max.x) / (max.x - min.x);
        const float dy = (2.0f * point.y - min.y - max.y) / (max.y - min.y);
        return dx * dx + dy * dy <= 1.0f;
    }
    const float dx = point.x - std::clamp(point.x, min.x + radius, max.x - radius);
    const float dy = point.y - std::clamp(point.y, min.y + radius, max.y - radius);
    return dx * dx + dy * dy <= radius * radius;
}

Shape erase(Shape shape) {
    shape.erases = true;
    return shape;
}

Shape ellipse(float x, float y, float radiusX, float radiusY) {
    Shape shape{Shape::Kind::Ellipse};
    shape.min = {x - radiusX, y - radiusY};
    shape.max = {x + radiusX, y + radiusY};
    return shape;
}

Shape circle(float x, float y, float radius) {
    return ellipse(x, y, radius, radius);
}

Shape box(float left, float top, float right, float bottom, float radius = 0.0f) {
    Shape shape{Shape::Kind::RoundedBox};
    shape.min = {left, top};
    shape.max = {right, bottom};
    shape.radius = radius;
    return shape;
}

Shape polygon(std::vector<Point> points) {
    Shape shape{Shape::Kind::Polygon};
    shape.points = std::move(points);
    return shape;
}

Shape bolt(float scale) {
    std::vector<Point> points{{14.5f, 1.0f}, {4.0f, 13.5f}, {10.5f, 13.5f}, {8.5f, 23.0f}, {20.0f, 9.5f}, {13.0f, 9.5f}};
    for (Point& point : points) {
        point = {12.0f + (point.x - 12.0f) * scale, 12.0f + (point.y - 12.0f) * scale};
    }
    return polygon(std::move(points));
}

void addShuriken(Shapes& shapes, float x, float y, float tipRadius, float innerRadius, float holeRadius) {
    std::vector<Point> points;
    for (int index = 0; index < 8; ++index) {
        const float radius = index % 2 == 0 ? tipRadius : innerRadius;
        const float angle = 0.78539816f * static_cast<float>(index) - 1.57079633f;
        points.push_back({x + radius * std::cos(angle), y + radius * std::sin(angle)});
    }
    shapes.push_back(polygon(std::move(points)));
    shapes.push_back(erase(circle(x, y, holeRadius)));
}

void addTalisman(Shapes& shapes, float x, float y, float width, float height) {
    const float center = x + width / 2.0f;
    shapes.push_back(box(x, y, x + width, y + height, 1.0f));
    shapes.push_back(erase(box(x + width * 0.2f, y + height * 0.18f, x + width * 0.8f, y + height * 0.28f)));
    shapes.push_back(erase(box(center - 1.0f, y + height * 0.18f, center + 1.0f, y + height * 0.82f)));
    shapes.push_back(erase(box(x + width * 0.2f, y + height * 0.45f, x + width * 0.8f, y + height * 0.55f)));
}

// Later shapes paint over, or erase, the earlier ones.
Shapes describeEffect(caps::Effect effect) {
    Shapes shapes;
    switch (effect) {
    case caps::Effect::Life:
        shapes = {box(8.5f, 2.0f, 15.5f, 22.0f, 1.5f), box(2.0f, 8.5f, 22.0f, 15.5f, 1.5f)};
        break;
    case caps::Effect::Ki:
        shapes = {bolt(1.0f)};
        break;
    case caps::Effect::EquipWeight:
        shapes = {circle(12.0f, 6.0f, 5.0f), erase(circle(12.0f, 6.0f, 2.3f)),
                  polygon({{6.0f, 9.0f}, {18.0f, 9.0f}, {22.0f, 22.0f}, {2.0f, 22.0f}})};
        break;
    case caps::Effect::KiPulse:
        shapes = {circle(12.0f, 12.0f, 10.2f), erase(bolt(0.86f))};
        break;
    case caps::Effect::NinjutsuPower:
        addShuriken(shapes, 12.0f, 12.0f, 11.8f, 5.4f, 2.2f);
        break;
    case caps::Effect::NinjutsuCapacity:
        addShuriken(shapes, 16.2f, 7.8f, 7.7f, 3.9f, 1.5f);
        addShuriken(shapes, 7.8f, 16.2f, 7.7f, 3.9f, 1.5f);
        break;
    case caps::Effect::OnmyoPower:
        addTalisman(shapes, 5.5f, 1.0f, 13.0f, 22.0f);
        break;
    case caps::Effect::OnmyoCapacity:
        shapes = {box(9.5f, 0.5f, 21.5f, 19.0f, 1.0f), erase(box(0.8f, 3.3f, 16.2f, 24.0f, 1.0f))};
        addTalisman(shapes, 2.5f, 5.0f, 12.0f, 18.5f);
        break;
    case caps::Effect::GuardianSpiritBond:
        shapes = {ellipse(9.0f, 6.5f, 2.7f, 3.8f), ellipse(15.0f, 6.5f, 2.7f, 3.8f), ellipse(3.8f, 11.5f, 2.5f, 3.3f),
                  ellipse(20.2f, 11.5f, 2.5f, 3.3f), ellipse(12.0f, 17.0f, 6.0f, 5.0f)};
        break;
    case caps::Effect::YokaiRealmResistance:
        shapes = {polygon({{2.0f, 1.0f}, {8.5f, 7.5f}, {15.5f, 7.5f}, {22.0f, 1.0f}, {21.0f, 13.0f}, {12.0f, 23.0f},
                           {3.0f, 13.0f}}),
                  erase(polygon({{6.0f, 11.0f}, {10.5f, 13.5f}, {7.0f, 14.5f}})),
                  erase(polygon({{18.0f, 11.0f}, {13.5f, 13.5f}, {17.0f, 14.5f}}))};
        break;
    }
    return shapes;
}

// Single-channel image with values from 0 to 1.
struct Mask {
    int side = 0;
    std::vector<float> values;

    explicit Mask(int sideLength)
        : side(sideLength), values(static_cast<std::size_t>(sideLength) * static_cast<std::size_t>(sideLength)) {}

    float& at(int x, int y) { return values[static_cast<std::size_t>(y * side + x)]; }
    float get(int x, int y) const {
        const bool isInside = x >= 0 && y >= 0 && x < side && y < side;
        return isInside ? values[static_cast<std::size_t>(y * side + x)] : 0.0f;
    }
};

Mask drawShapes(const Shapes& shapes, int side, int padding, int iconSize) {
    Mask mask(side);
    const float unitsPerSample = GridSize / static_cast<float>(iconSize * SamplesPerAxis);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            int covered = 0;
            for (int sample = 0; sample < SamplesPerAxis * SamplesPerAxis; ++sample) {
                const int sampleX = (x - padding) * SamplesPerAxis + sample % SamplesPerAxis;
                const int sampleY = (y - padding) * SamplesPerAxis + sample / SamplesPerAxis;
                const Point point{(static_cast<float>(sampleX) + 0.5f) * unitsPerSample,
                                  (static_cast<float>(sampleY) + 0.5f) * unitsPerSample};
                const auto top = std::find_if(shapes.rbegin(), shapes.rend(),
                                              [&](const Shape& shape) { return shape.contains(point); });
                covered += top != shapes.rend() && !top->erases ? 1 : 0;
            }
            mask.at(x, y) = static_cast<float>(covered) / static_cast<float>(SamplesPerAxis * SamplesPerAxis);
        }
    }
    return mask;
}

Mask grow(const Mask& source, int radius) {
    Mask result(source.side);
    for (int y = 0; y < source.side; ++y) {
        for (int x = 0; x < source.side; ++x) {
            float highest = 0.0f;
            for (int dy = -radius; dy <= radius; ++dy) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    highest = std::max(highest, source.get(x + dx, y + dy));
                }
            }
            result.at(x, y) = highest;
        }
    }
    return result;
}

Mask blur(const Mask& source, float sigma) {
    const int radius = std::max(1, static_cast<int>(std::ceil(sigma * 2.5f)));
    std::vector<float> weights;
    float total = 0.0f;
    for (int offset = -radius; offset <= radius; ++offset) {
        weights.push_back(std::exp(-static_cast<float>(offset * offset) / (2.0f * sigma * sigma)));
        total += weights.back();
    }
    const auto blurAxis = [&](const Mask& input, int stepX, int stepY) {
        Mask output(input.side);
        for (int y = 0; y < input.side; ++y) {
            for (int x = 0; x < input.side; ++x) {
                float sum = 0.0f;
                for (int offset = -radius; offset <= radius; ++offset) {
                    sum += input.get(x + offset * stepX, y + offset * stepY) *
                           weights[static_cast<std::size_t>(offset + radius)];
                }
                output.at(x, y) = sum / total;
            }
        }
        return output;
    };
    return blurAxis(blurAxis(source, 1, 0), 0, 1);
}

IconImage compose(const Shapes& shapes, std::uint32_t requestedSize) {
    const int iconSize = static_cast<int>(std::clamp(requestedSize, 8u, 256u));
    // The design was drawn with 16-pixel icons, for a 1080p screen.
    const float scale = static_cast<float>(iconSize) / 16.0f;
    // Two extra pixels because small icons round the shadow and outline up.
    const int padding = static_cast<int>(std::ceil(6.0f * scale)) + 2;
    const int side = iconSize + 2 * padding;
    const int shadowX = std::max(1, static_cast<int>(std::lround(scale)));
    const int shadowY = std::max(1, static_cast<int>(std::lround(3.0f * scale)));

    const Mask icon = drawShapes(shapes, side, padding, iconSize);
    const Mask outline = blur(grow(icon, std::max(1, static_cast<int>(std::lround(scale)))), 0.6f * scale);
    const Mask shadow = blur(icon, 0.45f * scale);

    IconImage image;
    image.width = static_cast<std::uint32_t>(side);
    image.height = image.width;
    image.padding = static_cast<std::uint32_t>(padding);
    image.rgba.reserve(icon.values.size() * 4u);
    constexpr std::array<float, 3> DarkColor{10.0f, 8.0f, 6.0f};
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const float light = icon.get(x, y);
            const float shade = std::min(1.0f, shadow.get(x - shadowX, y - shadowY) * 1.7f);
            const float dark = 1.0f - (1.0f - shade) * (1.0f - std::min(1.0f, outline.get(x, y)));
            const float alpha = light + dark * (1.0f - light);
            for (const float channel : DarkColor) {
                const float mixed = alpha > 0.0f ? (255.0f * light + channel * dark * (1.0f - light)) / alpha : 0.0f;
                image.rgba.push_back(static_cast<std::uint8_t>(std::lround(mixed)));
            }
            image.rgba.push_back(static_cast<std::uint8_t>(std::lround(alpha * 255.0f)));
        }
    }
    return image;
}

} // namespace

IconImage rasterizeEffect(caps::Effect effect, std::uint32_t iconSize) {
    return compose(describeEffect(effect), iconSize);
}

} // namespace nioh::statcaps::overlay
