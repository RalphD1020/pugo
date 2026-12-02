#include "pugo/core/catalog.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace pugo::core {
namespace {

struct PairRow {
  Material first;
  Material second;
  PairCoefficients coefficients;
};

// PE §5.8 seed table; structural/structural is the documented dry baseline.
constexpr std::array<PairRow, 10> kPairs = {
    {
        {
            .first = Material::kStructural,
            .second = Material::kStructural,
            .coefficients =
                {
                    .mu_static = 0.30,
                    .mu_kinetic = 0.20,
                    .restitution = 0.15,
                    .rolling_resistance = 0.0,
                },
        },
        {
            .first = Material::kStructural,
            .second = Material::kShell,
            .coefficients =
                {
                    .mu_static = 0.25,
                    .mu_kinetic = 0.18,
                    .restitution = 0.10,
                    .rolling_resistance = 0.00010,
                },
        },
        {
            .first = Material::kStructural,
            .second = Material::kGlass,
            .coefficients =
                {
                    .mu_static = 0.18,
                    .mu_kinetic = 0.12,
                    .restitution = 0.35,
                    .rolling_resistance = 0.00005,
                },
        },
        {
            .first = Material::kStructural,
            .second = Material::kLiner,
            .coefficients =
                {
                    .mu_static = 0.30,
                    .mu_kinetic = 0.20,
                    .restitution = 0.05,
                    .rolling_resistance = 0.0,
                },
        },
        {
            .first = Material::kShell,
            .second = Material::kShell,
            .coefficients =
                {
                    .mu_static = 0.25,
                    .mu_kinetic = 0.18,
                    .restitution = 0.10,
                    .rolling_resistance = 0.00010,
                },
        },
        {
            .first = Material::kShell,
            .second = Material::kGlass,
            .coefficients =
                {
                    .mu_static = 0.20,
                    .mu_kinetic = 0.14,
                    .restitution = 0.12,
                    .rolling_resistance = 0.00010,
                },
        },
        {
            .first = Material::kShell,
            .second = Material::kLiner,
            .coefficients =
                {
                    .mu_static = 0.45,
                    .mu_kinetic = 0.32,
                    .restitution = 0.04,
                    .rolling_resistance = 0.00020,
                },
        },
        {
            .first = Material::kGlass,
            .second = Material::kGlass,
            .coefficients =
                {
                    .mu_static = 0.15,
                    .mu_kinetic = 0.10,
                    .restitution = 0.65,
                    .rolling_resistance = 0.00003,
                },
        },
        {
            .first = Material::kGlass,
            .second = Material::kLiner,
            .coefficients =
                {
                    .mu_static = 0.40,
                    .mu_kinetic = 0.28,
                    .restitution = 0.12,
                    .rolling_resistance = 0.00020,
                },
        },
        {
            .first = Material::kLiner,
            .second = Material::kLiner,
            .coefficients =
                {
                    .mu_static = 0.50,
                    .mu_kinetic = 0.35,
                    .restitution = 0.05,
                    .rolling_resistance = 0.0,
                },
        },
    },
};

constexpr std::array<PortSpec, 1> kButtonPorts = {
    {
        {
            .port = Port::kPressed,
            .direction = PortDirection::kOut,
            .signal = PortSignal::kEvent,
            .manual = true,
        },
    },
};

constexpr std::array<PortSpec, 4> kCounterPorts = {
    {
        {
            .port = Port::kIncrement,
            .direction = PortDirection::kIn,
            .signal = PortSignal::kEvent,
            .manual = true,
        },
        {
            .port = Port::kReset,
            .direction = PortDirection::kIn,
            .signal = PortSignal::kEvent,
            .manual = true,
        },
        {
            .port = Port::kCount,
            .direction = PortDirection::kOut,
            .signal = PortSignal::kValue,
            .manual = false,
        },
        {
            .port = Port::kPower,
            .direction = PortDirection::kIn,
            .signal = PortSignal::kPower,
            .manual = false,
        },
    },
};

constexpr std::array<PortSpec, 2> kReservoirPorts = {
    {
        {
            .port = Port::kCharge,
            .direction = PortDirection::kIn,
            .signal = PortSignal::kWork,
            .manual = false,
        },
        {
            .port = Port::kSupply,
            .direction = PortDirection::kOut,
            .signal = PortSignal::kPower,
            .manual = false,
        },
    },
};

constexpr std::array<PortSpec, 1> kDisplayPorts = {
    {
        {
            .port = Port::kValue,
            .direction = PortDirection::kIn,
            .signal = PortSignal::kValue,
            .manual = false,
        },
    },
};

constexpr std::array<PortSpec, 2> kCatcherPorts = {
    {
        {
            .port = Port::kAccepted,
            .direction = PortDirection::kOut,
            .signal = PortSignal::kEvent,
            .manual = false,
        },
        {
            .port = Port::kHarvest,
            .direction = PortDirection::kOut,
            .signal = PortSignal::kWork,
            .manual = false,
        },
    },
};

constexpr std::array<PortSpec, 2> kDropperPorts = {
    {
        {
            .port = Port::kRelease,
            .direction = PortDirection::kIn,
            .signal = PortSignal::kEvent,
            .manual = true,
        },
        {
            .port = Port::kReleased,
            .direction = PortDirection::kOut,
            .signal = PortSignal::kEvent,
            .manual = false,
        },
    },
};

std::vector<Rect> RampFootprint(const PartParams& params) {
  const std::int32_t macros = params.length_macros;
  const std::int32_t drop = params.drop;
  if (drop == 0) {
    return {Rect{.x = 0, .y = 0, .w = macros * kFinePerMacro, .h = 1}};
  }
  // One band per macro column: the surface segment plus one thickness cell.
  const std::int32_t height = (macros * drop) + 1;
  std::vector<Rect> rects;
  rects.reserve(static_cast<std::size_t>(macros));
  for (std::int32_t column = 0; column < macros; ++column) {
    const std::int32_t slot = params.mirrored ? macros - 1 - column : column;
    rects.push_back(Rect{
        .x = column * kFinePerMacro,
        .y = height - ((slot + 1) * drop) - 1,
        .w = kFinePerMacro,
        .h = drop + 1,
    });
  }
  return rects;
}

}  // namespace

bool IsKnownKind(std::uint8_t raw) noexcept {
  switch (static_cast<PartKind>(raw)) {
    case PartKind::kRamp:
    case PartKind::kButton:
    case PartKind::kCounter:
    case PartKind::kDropper:
    case PartKind::kCatcher:
    case PartKind::kDisplay:
    case PartKind::kReservoir:
      return true;
    default:
      return false;
  }
}

std::string_view CatalogCode(PartKind kind) noexcept {
  switch (kind) {
    case PartKind::kRamp:
      return "K01";
    case PartKind::kButton:
      return "K29";
    case PartKind::kCounter:
      return "K33";
    case PartKind::kDropper:
      return "K40";
    case PartKind::kCatcher:
      return "K41";
    case PartKind::kReservoir:
      return "K74";
    default:
      return "K56";
  }
}

PairCoefficients GetPairCoefficients(Material first, Material second) noexcept {
  const auto low = std::min(first, second);
  const auto high = std::max(first, second);
  // The table is complete over every unordered pair, so the search always hits.
  const auto row = std::ranges::find_if(kPairs, [&](const PairRow& entry) {
    return entry.first == low && entry.second == high;
  });
  return row->coefficients;
}

bool Overlaps(const Rect& lhs, const Rect& rhs) noexcept {
  return lhs.x < rhs.x + rhs.w && rhs.x < lhs.x + lhs.w &&
         lhs.y < rhs.y + rhs.h && rhs.y < lhs.y + lhs.h;
}

bool IsApprovedStep(std::int32_t step) noexcept {
  return std::ranges::find(kCounterSteps, step) != kCounterSteps.end();
}

bool IsApprovedDrop(std::int32_t drop) noexcept {
  return std::ranges::find(kRampDrops, drop) != kRampDrops.end();
}

PartParams DefaultParams(PartKind kind) noexcept {
  PartParams params;
  params.padded = kind == PartKind::kCatcher;
  return params;
}

std::vector<Rect> Footprint(PartKind kind, const PartParams& params) {
  switch (kind) {
    case PartKind::kRamp:
      return RampFootprint(params);
    case PartKind::kButton:
    case PartKind::kDropper:
      return {Rect{.x = 0, .y = 0, .w = kFinePerMacro, .h = kFinePerMacro}};
    case PartKind::kReservoir:
      return {
          Rect{.x = 0, .y = 0, .w = 2 * kFinePerMacro, .h = 2 * kFinePerMacro}};
    default:  // Counter, Catcher, Display
      return {Rect{.x = 0, .y = 0, .w = 2 * kFinePerMacro, .h = kFinePerMacro}};
  }
}

Rect Bounds(PartKind kind, const PartParams& params) {
  const std::vector<Rect> rects = Footprint(kind, params);
  std::int32_t right = 0;
  std::int32_t top = 0;
  for (const Rect& rect : rects) {
    right = std::max(right, rect.x + rect.w);
    top = std::max(top, rect.y + rect.h);
  }
  return Rect{.x = 0, .y = 0, .w = right, .h = top};
}

std::span<const PortSpec> Ports(PartKind kind) noexcept {
  switch (kind) {
    case PartKind::kButton:
      return kButtonPorts;
    case PartKind::kCounter:
      return kCounterPorts;
    case PartKind::kDisplay:
      return kDisplayPorts;
    case PartKind::kCatcher:
      return kCatcherPorts;
    case PartKind::kDropper:
      return kDropperPorts;
    case PartKind::kReservoir:
      return kReservoirPorts;
    default:  // Ramp: passive
      return {};
  }
}

bool HasPort(PartKind kind, Port port) noexcept {
  return std::ranges::any_of(
      Ports(kind), [port](const PortSpec& spec) { return spec.port == port; });
}

bool IsHoused(PartKind kind) noexcept {
  return kind == PartKind::kButton || kind == PartKind::kCounter ||
         kind == PartKind::kDisplay || kind == PartKind::kReservoir;
}

PortSide GetPortSide(const PortSpec& spec) noexcept {
  const bool work =
      spec.signal == PortSignal::kPower || spec.signal == PortSignal::kWork;
  if (spec.direction == PortDirection::kIn) {
    return work ? PortSide::kBottom : PortSide::kLeft;
  }
  return work ? PortSide::kTop : PortSide::kRight;
}

PortSpec GetPortSpec(PartKind kind, Port port) noexcept {
  for (const PortSpec& spec : Ports(kind)) {
    if (spec.port == port) {
      return spec;
    }
  }
  return PortSpec{};
}

}  // namespace pugo::core
