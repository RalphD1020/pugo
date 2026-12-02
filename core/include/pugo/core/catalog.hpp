#ifndef PUGO_CORE_CATALOG_HPP
#define PUGO_CORE_CATALOG_HPP

// Released MVP-0 catalog subset (CC §3; stable K IDs), material pairs
// (PE §5.8 MAT-01), fine-lattice footprints (PE §5.1 AREA-01) and typed
// functional ports (SA §4.7 LIVE-01). Data only: no part kind has its own
// physics loop; the session compiles every placed part into the same bodies,
// shapes and functional operations.
//
// Board frame: y points up, one fine cell is 3 mm, twelve fine cells make one
// 36 mm macro cell. The construction ledge is the board's top edge; the Pugo
// dropper hangs from it. The catcher's base line is the project floor.
//
// See also: docs/reference/core.md (Catalog), game/src/domain/catalog_view.gd

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace pugo::core {

constexpr double kFineCellMeters = 0.003;
constexpr std::int32_t kFinePerMacro = 12;

enum class PartKind : std::uint8_t {
  kRamp = 1,        // K01 straight ramp / level ledge
  kButton = 29,     // K29 trigger button
  kCounter = 33,    // K33 counting wheel
  kDropper = 40,    // K40 Pugo dropper (source boundary)
  kCatcher = 41,    // K41 catcher / nest (acceptance boundary)
  kDisplay = 56,    // K56 number display
  kReservoir = 74,  // K74 drive reservoir (bounded stored work)
};

[[nodiscard]] bool IsKnownKind(std::uint8_t raw) noexcept;
[[nodiscard]] std::string_view CatalogCode(PartKind kind) noexcept;

enum class Material : std::uint8_t { kStructural, kShell, kGlass, kLiner };

struct PairCoefficients {
  double mu_static = 0.0;
  double mu_kinetic = 0.0;
  double restitution = 0.0;
  double rolling_resistance =
      0.0;  // meters (PE §5.8: a length, not a coefficient)
};

// Symmetric, complete over every released material pair.
[[nodiscard]] PairCoefficients GetPairCoefficients(Material first,
                                                   Material second) noexcept;

struct Rect {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t w = 0;
  std::int32_t h = 0;
};

[[nodiscard]] bool Overlaps(const Rect& lhs, const Rect& rhs) noexcept;

// Approved K01 slope family: fine-cell drop per macro run.
inline constexpr std::array<std::int32_t, 5> kRampDrops = {0, 2, 3, 4, 6};
[[nodiscard]] bool IsApprovedDrop(std::int32_t drop) noexcept;
constexpr std::int32_t kRampMinMacros = 1;
constexpr std::int32_t kRampMaxMacros = 8;

struct PartParams {
  std::int32_t length_macros = 2;  // K01 run in macro cells
  std::int32_t drop = 3;           // K01 fine-cell drop per macro
  bool mirrored = false;           // K01 descends to the left when set
  bool padded = false;        // eligible faces use the protective liner (P09)
  bool auto_release = false;  // K40 + K21 cycle keeper: release when ready
  std::int32_t step = 1;      // K33 batch advance: indexes per activation
};

// Approved K33 batch steps (repeated ratchet indexing per activation).
inline constexpr std::array<std::int32_t, 4> kCounterSteps = {1, 2, 5, 10};
[[nodiscard]] bool IsApprovedStep(std::int32_t step) noexcept;

// Default parameters a new part of this kind starts with.
[[nodiscard]] PartParams DefaultParams(PartKind kind) noexcept;

// Footprint in fine cells relative to the part anchor (its bottom-left corner).
[[nodiscard]] std::vector<Rect> Footprint(PartKind kind,
                                          const PartParams& params);
// Bounding box of the footprint.
[[nodiscard]] Rect Bounds(PartKind kind, const PartParams& params);

enum class PortDirection : std::uint8_t { kOut, kIn };
// Event and Value carry information only and never supply work. Power is a
// supply a consumer draws from; Work is energy a harvester transfers into a
// store (ENERGY-001).
enum class PortSignal : std::uint8_t { kEvent, kValue, kPower, kWork };

enum class Port : std::uint8_t {
  kPressed,    // K29 out event
  kIncrement,  // K33 in event
  kReset,      // K33 in event
  kCount,      // K33 out value
  kValue,      // K56 in value
  kAccepted,   // K41 out event (safe physical arrival)
  kRelease,    // K40 in event (request one release)
  kReleased,   // K40 out event
  kCharge,     // K74 in work (stores what a harvester transfers)
  kSupply,     // K74 out power
  kPower,      // K33 in power (machine-driven indexing draws work)
  kHarvest,    // K41 out work (the master payload's captured descent)
};

struct PortSpec {
  Port port = Port::kPressed;
  PortDirection direction = PortDirection::kOut;
  PortSignal signal = PortSignal::kEvent;
  bool manual = false;  // also operable directly by the player (INPUT-01)
};

[[nodiscard]] std::span<const PortSpec> Ports(PartKind kind) noexcept;
[[nodiscard]] bool HasPort(PartKind kind, Port port) noexcept;

// Ready-made housed Components (HOUSING-001): their organizational housing is
// presentation only; their fixed body is an indestructible physical enclosure
// with ordinary material contact, padded when the player chooses.
[[nodiscard]] bool IsHoused(PartKind kind) noexcept;

// Which housing edge an integration point opens on: information ports take
// inputs on the left and give outputs on the right; work ports (Power, Work)
// take from below and give from above.
enum class PortSide : std::uint8_t { kLeft, kRight, kBottom, kTop };
[[nodiscard]] PortSide GetPortSide(const PortSpec& spec) noexcept;
[[nodiscard]] PortSpec GetPortSpec(PartKind kind, Port port) noexcept;

}  // namespace pugo::core

#endif  // PUGO_CORE_CATALOG_HPP
