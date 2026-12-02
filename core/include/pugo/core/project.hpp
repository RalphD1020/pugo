#ifndef PUGO_CORE_PROJECT_HPP
#define PUGO_CORE_PROJECT_HPP

// Canonical Project document and transactional editing (spec EDIT-001;
// EDA-09, EDIT-EVT-01, INSPECT-01). A Project is the authoritative,
// presentation-free description of a little world: placed Parts on the fine
// lattice, typed functional Links between their ports, and Devices that group
// Parts into purposeful compositions. Every edit is atomic: it is applied to a
// copy, the whole copy is validated, and only a valid copy replaces the
// document. Rejections carry a reason and never mutate anything.
//
// Layout rules (UX: new projects and lessons): the Pugo dropper hangs from
// the construction ledge (the board's top edge); the catcher sits anywhere
// below it and its base line is the project floor. Every other Part lives
// between the floor and the ledge.
//
// See also: docs/reference/core.md (Project), game/src/domain/project_editor.gd

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/sha256.hpp"

namespace pugo::core {

using EntityId = std::uint32_t;

// 2: K74 reservoir, power ports, counter step; 3: Device function contracts
constexpr std::uint16_t kProjectSchema = 3;
constexpr std::int32_t kMinBoardMacros = 4;
constexpr std::int32_t kMaxBoardMacros = 16;
constexpr std::size_t kMaxParts = 256;
constexpr std::size_t kMaxLinks = 512;
constexpr std::size_t kMaxDevices = 64;
constexpr std::size_t kMaxLabelBytes = 64;
constexpr std::size_t kMaxProjectBytes = 1U << 20U;

struct PlacedPart {
  EntityId id = 0;
  PartKind kind = PartKind::kRamp;
  std::int32_t x =
      0;  // fine cells, anchor = bottom-left of the footprint bounds
  std::int32_t y = 0;
  PartParams params;
  std::string label;
};

struct PortRef {
  EntityId part = 0;
  Port port = Port::kPressed;

  friend bool operator==(const PortRef&, const PortRef&) = default;
};

struct Link {
  EntityId id = 0;
  PortRef from;
  PortRef to;
};

// A Device's qualified functional contract (ECON-001): only a Device whose
// members can actually perform its function is valid, and only qualified
// Devices produce Eggbucks. None groups Parts organizationally.
enum class DeviceFunction : std::uint8_t {
  kNone,
  kCounter,  // a counter's committed counts (Little Clicker)
  kJourney,  // the master payload's safe catches (Little Journey)
};

[[nodiscard]] constexpr bool IsKnownFunction(std::uint8_t raw) noexcept {
  return raw <= static_cast<std::uint8_t>(DeviceFunction::kJourney);
}

struct Device {
  EntityId id = 0;
  std::string label;
  std::vector<EntityId> members;
  DeviceFunction function = DeviceFunction::kNone;
};

struct ProjectDocument {
  std::string name;
  std::int32_t board_width = 8;  // macro cells
  std::int32_t board_height = 8;
  EntityId next_id = 1;
  std::vector<PlacedPart> parts;
  std::vector<Link> links;
  std::vector<Device> devices;
};

enum class Reason : std::uint8_t {
  kOk,
  kBoardSize,
  kLimit,
  kDuplicateId,
  kUnknownEntity,
  kRequiresOneDropper,
  kRequiresOneCatcher,
  kInvalidParams,
  kOutOfBounds,
  kDropperNotOnLedge,
  kCatcherTooHigh,
  kBelowFloor,
  kOverlap,
  kInvalidLink,
  kDuplicateLink,
  kInputTaken,
  kInvalidDevice,
  kProtectedPart,
  kLabelTooLong,
  kMalformed,
  kNothingToUndo,
  kRunActive,  // construction edits need a paused run (RUN-ACTIVE-01)
};

// The fine-cell y of the construction ledge (the board's top edge).
[[nodiscard]] std::int32_t LedgeLine(const ProjectDocument& document) noexcept;
// The fine-cell y of the floor: the catcher's base line, or 0 without one.
[[nodiscard]] std::int32_t FloorLine(const ProjectDocument& document) noexcept;

[[nodiscard]] const PlacedPart* FindPart(const ProjectDocument& document,
                                         EntityId entity) noexcept;
// The first part of `kind`, or 0 (never a valid id) when there is none.
[[nodiscard]] EntityId FindPartOfKind(const ProjectDocument& document,
                                      PartKind kind) noexcept;

// Validates every structural, layout and functional rule.
[[nodiscard]] Reason Validate(const ProjectDocument& document);

// A blank new Project: the Pugo dropper on the ledge and a padded catcher on
// the floor directly beneath it, nothing else.
[[nodiscard]] ProjectDocument BlankProject(std::string name);

[[nodiscard]] std::vector<std::uint8_t> Encode(const ProjectDocument& document);
// Bounded decode of untrusted bytes followed by `Validate`.
struct DecodeResult {
  Reason reason = Reason::kMalformed;
  ProjectDocument document;
};
[[nodiscard]] DecodeResult Decode(std::span<const std::uint8_t> bytes);
[[nodiscard]] Sha256Digest Digest(const ProjectDocument& document);

enum class EditKind : std::uint8_t {
  kPlacePart,
  kMovePart,
  kRemovePart,
  kSetParams,
  kAddLink,
  kRemoveLink,
  kRenameProject,
  kRenamePart,
  kCreateDevice,
  kRenameDevice,
  kDissolveDevice,
};

// True for an EditKind value; raw integers from a boundary are checked first.
[[nodiscard]] constexpr bool IsKnownEdit(std::uint8_t raw) noexcept {
  return raw <= static_cast<std::uint8_t>(EditKind::kDissolveDevice);
}

struct Edit {
  EditKind kind = EditKind::kPlacePart;
  EntityId target = 0;  // part, link or device the edit addresses
  PartKind part_kind = PartKind::kRamp;  // PlacePart
  std::int32_t x = 0;                    // PlacePart, MovePart
  std::int32_t y = 0;
  PartParams params;  // PlacePart, SetParams
  PortRef from;       // AddLink
  PortRef to;
  std::string label;                                // Rename*, CreateDevice
  std::vector<EntityId> members;                    // CreateDevice
  DeviceFunction function = DeviceFunction::kNone;  // CreateDevice
};

struct EditResult {
  Reason reason = Reason::kOk;
  EntityId created = 0;  // id assigned by PlacePart, AddLink or CreateDevice
};

// Applies one edit atomically to `document`.
EditResult ApplyEdit(ProjectDocument& document, const Edit& edit);

// Undo/redo over exact document snapshots (bounded history). Every accepted
// edit increments the revision; a fresh edit truncates the redo branch.
class Editor {
 public:
  static constexpr std::size_t kHistory = 64;

  explicit Editor(ProjectDocument document) : document_(std::move(document)) {}

  EditResult Apply(const Edit& edit);
  Reason Undo();
  Reason Redo();
  // While a run is active the construction is locked: apply, undo and redo
  // return Reason::kRunActive and change nothing.
  void SetRunActive(bool active) noexcept { run_active_ = active; }
  [[nodiscard]] bool RunActive() const noexcept { return run_active_; }

  [[nodiscard]] const ProjectDocument& Document() const noexcept {
    return document_;
  }
  [[nodiscard]] std::uint64_t Revision() const noexcept { return revision_; }
  [[nodiscard]] bool CanUndo() const noexcept { return !undo_.empty(); }
  [[nodiscard]] bool CanRedo() const noexcept { return !redo_.empty(); }

 private:
  ProjectDocument document_;
  std::vector<ProjectDocument> undo_;
  std::vector<ProjectDocument> redo_;
  std::uint64_t revision_ = 0;
  bool run_active_ = false;
};

}  // namespace pugo::core

#endif  // PUGO_CORE_PROJECT_HPP
