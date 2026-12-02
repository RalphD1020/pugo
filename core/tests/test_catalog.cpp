// Catalog data: stable codes, complete symmetric material pairs (PE §5.8),
// footprints and typed ports.
//
// See also: core/include/pugo/core/catalog.hpp

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "harness.hpp"
#include "pugo/core/catalog.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Material;
using pugo::core::PartKind;
using pugo::core::PartParams;
using pugo::core::Port;
using pugo::core::PortDirection;
using pugo::core::PortSignal;
using pugo::core::Rect;
using pugo::test::Case;
using pugo::test::Context;

constexpr std::array<PartKind, 7> kKinds = {
    PartKind::kRamp,      PartKind::kButton,  PartKind::kCounter,
    PartKind::kDropper,   PartKind::kCatcher, PartKind::kDisplay,
    PartKind::kReservoir,
};

void StableCodes(Context& ctx) {
  constexpr std::array<const char*, 7> kCodes = {"K01", "K29", "K33", "K40",
                                                 "K41", "K56", "K74"};
  for (std::size_t index = 0; index < kKinds.size(); ++index) {
    ctx.Check(pugo::core::IsKnownKind(static_cast<std::uint8_t>(kKinds[index])),
              "known kind");
    ctx.CheckEqual(pugo::core::CatalogCode(kKinds[index]), kCodes[index],
                   "catalog code");
  }
  for (const std::uint8_t raw : std::array<std::uint8_t, 3>{0, 2, 255}) {
    ctx.Check(!pugo::core::IsKnownKind(raw), "unknown kind");
  }
}

void MaterialPairsAreSymmetricAndSeeded(Context& ctx) {
  constexpr std::array<Material, 4> kMaterials = {
      Material::kStructural,
      Material::kShell,
      Material::kGlass,
      Material::kLiner,
  };
  for (const Material outer : kMaterials) {
    for (const Material inner : kMaterials) {
      const auto forward = pugo::core::GetPairCoefficients(outer, inner);
      const auto backward = pugo::core::GetPairCoefficients(inner, outer);
      ctx.Check(forward.mu_static == backward.mu_static &&
                    forward.restitution == backward.restitution,
                "pair is symmetric");
      ctx.Check(forward.mu_kinetic <= forward.mu_static,
                "kinetic never exceeds static");
    }
  }
  const auto shell_liner =
      pugo::core::GetPairCoefficients(Material::kLiner, Material::kShell);
  ctx.Check(shell_liner.mu_static == 0.45 && shell_liner.mu_kinetic == 0.32 &&
                shell_liner.restitution == 0.04 &&
                shell_liner.rolling_resistance == 0.0002,
            "shell/liner row from PE §5.8");
  const auto glass_glass =
      pugo::core::GetPairCoefficients(Material::kGlass, Material::kGlass);
  ctx.Check(glass_glass.restitution == 0.65, "glass/glass restitution");
}

void RectanglesOverlapOnlyWithSharedArea(Context& ctx) {
  const Rect base{.x = 0, .y = 0, .w = 10, .h = 10};
  ctx.Check(pugo::core::Overlaps(base, Rect{.x = 5, .y = 5, .w = 10, .h = 10}),
            "overlap");
  ctx.Check(!pugo::core::Overlaps(base, Rect{.x = 10, .y = 0, .w = 5, .h = 5}),
            "touch right");
  ctx.Check(!pugo::core::Overlaps(Rect{.x = 10, .y = 0, .w = 5, .h = 5}, base),
            "touch left");
  ctx.Check(!pugo::core::Overlaps(base, Rect{.x = 0, .y = 10, .w = 5, .h = 5}),
            "touch top");
  ctx.Check(!pugo::core::Overlaps(Rect{.x = 0, .y = 10, .w = 5, .h = 5}, base),
            "touch bottom");
}

void RampFootprintFollowsTheSlope(Context& ctx) {
  ctx.Check(pugo::core::IsApprovedDrop(4) && !pugo::core::IsApprovedDrop(5),
            "slope family");
  PartParams level;
  level.length_macros = 3;
  level.drop = 0;
  const std::vector<Rect> flat = pugo::core::Footprint(PartKind::kRamp, level);
  ctx.Check(flat.size() == 1 && flat[0].w == 36 && flat[0].h == 1,
            "level ledge is one band");

  PartParams sloped;
  sloped.length_macros = 2;
  sloped.drop = 3;
  const std::vector<Rect> descending =
      pugo::core::Footprint(PartKind::kRamp, sloped);
  // Height 2*3+1 = 7: the first column holds the high end.
  ctx.Check(descending.size() == 2, "one band per macro column");
  ctx.Check(descending[0].y == 3 && descending[0].h == 4,
            "first column is high");
  ctx.Check(descending[1].x == 12 && descending[1].y == 0,
            "second column is low");
  sloped.mirrored = true;
  const std::vector<Rect> mirrored =
      pugo::core::Footprint(PartKind::kRamp, sloped);
  ctx.Check(mirrored[0].y == 0 && mirrored[1].y == 3,
            "mirroring swaps the high end");
  const Rect box = pugo::core::Bounds(PartKind::kRamp, sloped);
  ctx.Check(box.w == 24 && box.h == 7, "bounds span every band");
}

void FixedFootprintsAndDefaults(Context& ctx) {
  for (const PartKind kind : {PartKind::kButton, PartKind::kDropper}) {
    const Rect box = pugo::core::Bounds(kind, pugo::core::DefaultParams(kind));
    ctx.Check(box.w == 12 && box.h == 12, "one macro cell");
  }
  for (const PartKind kind :
       {PartKind::kCounter, PartKind::kCatcher, PartKind::kDisplay}) {
    const Rect box = pugo::core::Bounds(kind, pugo::core::DefaultParams(kind));
    ctx.Check(box.w == 24 && box.h == 12, "two macro cells");
  }
  ctx.Check(pugo::core::DefaultParams(PartKind::kCatcher).padded,
            "catchers start padded");
  ctx.Check(!pugo::core::DefaultParams(PartKind::kRamp).padded,
            "guides start bare");
}

void TypedPorts(Context& ctx) {
  ctx.Check(pugo::core::Ports(PartKind::kRamp).empty(), "ramps are passive");
  ctx.Check(pugo::core::Ports(PartKind::kCounter).size() == 4,
            "counter ports include power");
  ctx.Check(
      pugo::core::GetPortSpec(PartKind::kReservoir, Port::kSupply).signal ==
          PortSignal::kPower,
      "a reservoir supplies work");
  ctx.Check(pugo::core::IsApprovedStep(5) && !pugo::core::IsApprovedStep(3),
            "batch steps are approved values");
  const Rect reserve = pugo::core::Bounds(
      PartKind::kReservoir, pugo::core::DefaultParams(PartKind::kReservoir));
  ctx.Check(reserve.w == 24 && reserve.h == 24, "a 2×2 reservoir");
  ctx.Check(pugo::core::HasPort(PartKind::kButton, Port::kPressed),
            "button press");
  ctx.Check(pugo::core::HasPort(PartKind::kDisplay, Port::kValue),
            "display value");
  ctx.Check(pugo::core::HasPort(PartKind::kCatcher, Port::kAccepted),
            "catcher acceptance");
  ctx.Check(pugo::core::HasPort(PartKind::kDropper, Port::kReleased),
            "dropper release event");
  ctx.Check(!pugo::core::HasPort(PartKind::kButton, Port::kCount),
            "button has no count");
  const auto count = pugo::core::GetPortSpec(PartKind::kCounter, Port::kCount);
  ctx.Check(count.direction == PortDirection::kOut &&
                count.signal == PortSignal::kValue && !count.manual,
            "count is a value output");
  const auto release =
      pugo::core::GetPortSpec(PartKind::kDropper, Port::kRelease);
  ctx.Check(release.direction == PortDirection::kIn && release.manual,
            "release is manual input");
  const auto missing = pugo::core::GetPortSpec(PartKind::kButton, Port::kValue);
  ctx.Check(missing.port == Port::kPressed && !missing.manual,
            "missing port yields default");
}

void HousedComponentsAndOpenings(Context& ctx) {
  constexpr std::array<bool, 7> kHoused = {false, true, true, false,
                                           false, true, true};
  for (std::size_t index = 0; index < kKinds.size(); ++index) {
    ctx.Check(pugo::core::IsHoused(kKinds[index]) == kHoused[index],
              "button, counter, display and reserve arrive housed");
  }
  using pugo::core::PortSide;
  const auto side = [](PartKind kind, Port port) {
    return pugo::core::GetPortSide(pugo::core::GetPortSpec(kind, port));
  };
  ctx.Check(side(PartKind::kCounter, Port::kIncrement) == PortSide::kLeft,
            "inputs open left");
  ctx.Check(side(PartKind::kCounter, Port::kCount) == PortSide::kRight,
            "outputs open right");
  ctx.Check(side(PartKind::kCounter, Port::kPower) == PortSide::kBottom,
            "drawn work enters below");
  ctx.Check(side(PartKind::kReservoir, Port::kSupply) == PortSide::kTop,
            "supplied work leaves above");
  ctx.Check(side(PartKind::kReservoir, Port::kCharge) == PortSide::kBottom,
            "stored work enters below");
  ctx.Check(side(PartKind::kCatcher, Port::kHarvest) == PortSide::kTop,
            "harvested work leaves above");
}

constexpr std::array<Case, 7> kCases = {
    {
        {.name = "housed_components_and_openings",
         .run = HousedComponentsAndOpenings},
        {.name = "stable_codes", .run = StableCodes},
        {
            .name = "material_pairs_are_symmetric_and_seeded",
            .run = MaterialPairsAreSymmetricAndSeeded,
        },
        {
            .name = "rectangles_overlap_only_with_shared_area",
            .run = RectanglesOverlapOnlyWithSharedArea,
        },
        {.name = "ramp_footprint_follows_the_slope",
         .run = RampFootprintFollowsTheSlope},
        {.name = "fixed_footprints_and_defaults",
         .run = FixedFootprintsAndDefaults},
        {.name = "typed_ports", .run = TypedPorts},
    },
};

}  // namespace

void pugo::tests::RunCatalog(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Catalog", kCases, totals);
}
