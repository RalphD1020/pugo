#include "pugo/core/project.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/sha256.hpp"

namespace pugo::core {
namespace {

constexpr std::uint32_t kMagic = 0x4F475550U;  // "PUGO" little-endian
constexpr std::uint8_t kLastPort = static_cast<std::uint8_t>(Port::kHarvest);

bool LabelFits(const std::string& label) noexcept {
  return label.size() <= kMaxLabelBytes;
}

PlacedPart* FindMutablePart(ProjectDocument& document,
                            EntityId entity) noexcept {
  const auto found = std::ranges::find(document.parts, entity, &PlacedPart::id);
  return found == document.parts.end() ? nullptr : &*found;
}

Reason ValidateParams(const PlacedPart& part) noexcept {
  const PartParams& params = part.params;
  if (part.kind == PartKind::kRamp) {
    const bool valid = params.length_macros >= kRampMinMacros &&
                       params.length_macros <= kRampMaxMacros &&
                       IsApprovedDrop(params.drop) && !params.auto_release;
    return valid ? Reason::kOk : Reason::kInvalidParams;
  }
  const PartParams defaults = DefaultParams(part.kind);
  const bool geometry_default =
      params.length_macros == defaults.length_macros &&
      params.drop == defaults.drop && !params.mirrored;
  const bool step_allowed = part.kind == PartKind::kCounter
                                ? IsApprovedStep(params.step)
                                : params.step == defaults.step;
  const bool padding_allowed =
      !params.padded || part.kind == PartKind::kCatcher || IsHoused(part.kind);
  const bool release_allowed =
      !params.auto_release || part.kind == PartKind::kDropper;
  return geometry_default && padding_allowed && release_allowed && step_allowed
             ? Reason::kOk
             : Reason::kInvalidParams;
}

Reason ValidateIds(const ProjectDocument& document) {
  std::vector<EntityId> ids;
  ids.reserve(document.parts.size() + document.links.size() +
              document.devices.size());
  for (const PlacedPart& part : document.parts) {
    ids.push_back(part.id);
  }
  for (const Link& link : document.links) {
    ids.push_back(link.id);
  }
  for (const Device& device : document.devices) {
    ids.push_back(device.id);
  }
  std::ranges::sort(ids);
  // validate_counts runs first, so the dropper and catcher guarantee ids exist.
  const bool unique = std::ranges::adjacent_find(ids) == ids.end();
  const bool in_range = ids.front() > 0 && ids.back() < document.next_id;
  return unique && in_range ? Reason::kOk : Reason::kDuplicateId;
}

Reason ValidatePartLayout(const ProjectDocument& document,
                          const PlacedPart& part) {
  const Rect box = Bounds(part.kind, part.params);
  const std::int32_t width = document.board_width * kFinePerMacro;
  const std::int32_t ledge = LedgeLine(document);
  if (part.x < 0 || part.y < 0 || part.x + box.w > width ||
      part.y + box.h > ledge) {
    return Reason::kOutOfBounds;
  }
  if (part.kind == PartKind::kDropper) {
    return part.y + box.h == ledge ? Reason::kOk : Reason::kDropperNotOnLedge;
  }
  if (part.kind == PartKind::kCatcher) {
    // Keeps the dropper's mouth row clear above the catcher.
    return part.y + box.h <= ledge - kFinePerMacro ? Reason::kOk
                                                   : Reason::kCatcherTooHigh;
  }
  return part.y >= FloorLine(document) ? Reason::kOk : Reason::kBelowFloor;
}

std::vector<Rect> PlacedFootprint(const PlacedPart& part) {
  std::vector<Rect> rects = Footprint(part.kind, part.params);
  for (Rect& rect : rects) {
    rect.x += part.x;
    rect.y += part.y;
  }
  return rects;
}

bool PartsOverlap(const PlacedPart& lhs, const PlacedPart& rhs) {
  const std::vector<Rect> first = PlacedFootprint(lhs);
  const std::vector<Rect> second = PlacedFootprint(rhs);
  return std::ranges::any_of(first, [&](const Rect& left) {
    return std::ranges::any_of(
        second, [&](const Rect& right) { return Overlaps(left, right); });
  });
}

Reason ValidateLayout(const ProjectDocument& document) {
  for (const PlacedPart& part : document.parts) {
    const Reason params = ValidateParams(part);
    if (params != Reason::kOk) {
      return params;
    }
    const Reason layout = ValidatePartLayout(document, part);
    if (layout != Reason::kOk) {
      return layout;
    }
  }
  for (std::size_t first = 0; first < document.parts.size(); ++first) {
    for (std::size_t second = first + 1; second < document.parts.size();
         ++second) {
      if (PartsOverlap(document.parts[first], document.parts[second])) {
        return Reason::kOverlap;
      }
    }
  }
  return Reason::kOk;
}

Reason ValidateLink(const ProjectDocument& document, const Link& link) {
  const PlacedPart* const source = FindPart(document, link.from.part);
  const PlacedPart* const target = FindPart(document, link.to.part);
  if (source == nullptr || target == nullptr) {
    return Reason::kUnknownEntity;
  }
  if (source == target || !HasPort(source->kind, link.from.port) ||
      !HasPort(target->kind, link.to.port)) {
    return Reason::kInvalidLink;
  }
  const PortSpec out = GetPortSpec(source->kind, link.from.port);
  const PortSpec input = GetPortSpec(target->kind, link.to.port);
  const bool typed = out.direction == PortDirection::kOut &&
                     input.direction == PortDirection::kIn &&
                     out.signal == input.signal;
  return typed ? Reason::kOk : Reason::kInvalidLink;
}

Reason ValidateLinks(const ProjectDocument& document) {
  for (std::size_t index = 0; index < document.links.size(); ++index) {
    const Link& link = document.links[index];
    const Reason reason = ValidateLink(document, link);
    if (reason != Reason::kOk) {
      return reason;
    }
    const auto earlier = std::span(document.links).first(index);
    const auto same_to = [&](const Link& other) { return other.to == link.to; };
    if (std::ranges::any_of(earlier, [&](const Link& other) {
          return same_to(other) && other.from == link.from;
        })) {
      return Reason::kDuplicateLink;
    }
    const bool value_input =
        GetPortSpec(FindPart(document, link.to.part)->kind, link.to.port)
            .signal == PortSignal::kValue;
    if (value_input && std::ranges::any_of(earlier, same_to)) {
      return Reason::kInputTaken;
    }
  }
  return Reason::kOk;
}

// A Device qualifies for its function only if its own members can perform
// it: a counter for Counter; Pugo's dropper and the catcher for Journey.
bool PerformsFunction(const ProjectDocument& document, const Device& device) {
  const auto has = [&](PartKind kind) {
    return std::ranges::any_of(device.members, [&](EntityId member) {
      return FindPart(document, member)->kind == kind;
    });
  };
  switch (device.function) {
    case DeviceFunction::kCounter:
      return has(PartKind::kCounter);
    case DeviceFunction::kJourney:
      return has(PartKind::kDropper) && has(PartKind::kCatcher);
    default:  // None: organizational grouping
      return true;
  }
}

Reason ValidateDevices(const ProjectDocument& document) {
  std::vector<EntityId> grouped;
  for (const Device& device : document.devices) {
    if (!LabelFits(device.label)) {
      return Reason::kLabelTooLong;
    }
    if (device.members.empty()) {
      return Reason::kInvalidDevice;
    }
    for (const EntityId member : device.members) {
      if (FindPart(document, member) == nullptr) {
        return Reason::kInvalidDevice;
      }
      grouped.push_back(member);
    }
    if (!PerformsFunction(document, device)) {
      return Reason::kInvalidDevice;
    }
  }
  std::ranges::sort(grouped);
  return std::ranges::adjacent_find(grouped) == grouped.end()
             ? Reason::kOk
             : Reason::kInvalidDevice;
}

Reason ValidateCounts(const ProjectDocument& document) {
  const bool board = document.board_width >= kMinBoardMacros &&
                     document.board_width <= kMaxBoardMacros &&
                     document.board_height >= kMinBoardMacros &&
                     document.board_height <= kMaxBoardMacros;
  if (!board) {
    return Reason::kBoardSize;
  }
  if (document.parts.size() > kMaxParts || document.links.size() > kMaxLinks ||
      document.devices.size() > kMaxDevices) {
    return Reason::kLimit;
  }
  if (!LabelFits(document.name) ||
      !std::ranges::all_of(document.parts, LabelFits, &PlacedPart::label)) {
    return Reason::kLabelTooLong;
  }
  const auto count = [&](PartKind kind) {
    return std::ranges::count(document.parts, kind, &PlacedPart::kind);
  };
  if (count(PartKind::kDropper) != 1) {
    return Reason::kRequiresOneDropper;
  }
  return count(PartKind::kCatcher) == 1 ? Reason::kOk
                                        : Reason::kRequiresOneCatcher;
}

Reason RemovePart(ProjectDocument& document, EntityId entity) {
  const PlacedPart* const part = FindPart(document, entity);
  if (part == nullptr) {
    return Reason::kUnknownEntity;
  }
  if (part->kind == PartKind::kDropper || part->kind == PartKind::kCatcher) {
    return Reason::kProtectedPart;
  }
  std::erase_if(document.parts, [entity](const PlacedPart& entry) {
    return entry.id == entity;
  });
  std::erase_if(document.links, [entity](const Link& link) {
    return link.from.part == entity || link.to.part == entity;
  });
  for (Device& device : document.devices) {
    std::erase(device.members, entity);
  }
  std::erase_if(document.devices,
                [](const Device& device) { return device.members.empty(); });
  return Reason::kOk;
}

Device* FindDevice(ProjectDocument& document, EntityId entity) noexcept {
  const auto found = std::ranges::find(document.devices, entity, &Device::id);
  return found == document.devices.end() ? nullptr : &*found;
}

Reason MutatePart(ProjectDocument& document, const Edit& edit) {
  PlacedPart* const part = FindMutablePart(document, edit.target);
  if (part == nullptr) {
    return Reason::kUnknownEntity;
  }
  switch (edit.kind) {
    case EditKind::kMovePart:
      part->x = edit.x;
      part->y = edit.y;
      break;
    case EditKind::kSetParams:
      part->params = edit.params;
      break;
    default:
      part->label = edit.label;
      break;
  }
  return Reason::kOk;
}

Reason MutateDevice(ProjectDocument& document, const Edit& edit) {
  Device* const device = FindDevice(document, edit.target);
  if (device == nullptr) {
    return Reason::kUnknownEntity;
  }
  if (edit.kind == EditKind::kRenameDevice) {
    device->label = edit.label;
  } else {
    std::erase_if(document.devices,
                  [&](const Device& entry) { return entry.id == edit.target; });
  }
  return Reason::kOk;
}

Reason Mutate(ProjectDocument& document, const Edit& edit, EntityId& created) {
  switch (edit.kind) {
    case EditKind::kPlacePart:
      created = document.next_id++;
      document.parts.push_back(PlacedPart{
          .id = created,
          .kind = edit.part_kind,
          .x = edit.x,
          .y = edit.y,
          .params = edit.params,
          .label = edit.label,
      });
      return Reason::kOk;
    case EditKind::kRemovePart:
      return RemovePart(document, edit.target);
    case EditKind::kAddLink:
      created = document.next_id++;
      document.links.push_back(
          Link{.id = created, .from = edit.from, .to = edit.to});
      return Reason::kOk;
    case EditKind::kRemoveLink:
      return std::erase_if(
                 document.links,
                 [&](const Link& link) { return link.id == edit.target; }) == 0
                 ? Reason::kUnknownEntity
                 : Reason::kOk;
    case EditKind::kRenameProject:
      document.name = edit.label;
      return Reason::kOk;
    case EditKind::kCreateDevice:
      created = document.next_id++;
      document.devices.push_back(Device{
          .id = created,
          .label = edit.label,
          .members = edit.members,
          .function = edit.function,
      });
      return Reason::kOk;
    case EditKind::kRenameDevice:
    case EditKind::kDissolveDevice:
      return MutateDevice(document, edit);
    default:  // MovePart, SetParams, RenamePart
      return MutatePart(document, edit);
  }
}

void WriteParams(ByteWriter& writer, const PartParams& params) {
  writer.I32(params.length_macros);
  writer.I32(params.drop);
  writer.Boolean(params.mirrored);
  writer.Boolean(params.padded);
  writer.Boolean(params.auto_release);
  writer.I32(params.step);
}

PartParams ReadParams(ByteReader& reader) {
  PartParams params;
  params.length_macros = reader.I32();
  params.drop = reader.I32();
  params.mirrored = reader.Boolean();
  params.padded = reader.Boolean();
  params.auto_release = reader.Boolean();
  params.step = reader.I32();
  return params;
}

PartKind ReadKind(ByteReader& reader) {
  const std::uint8_t raw = reader.U8();
  if (!IsKnownKind(raw)) {
    reader.Fail();
    return PartKind::kRamp;
  }
  return static_cast<PartKind>(raw);
}

Port ReadPort(ByteReader& reader) {
  const std::uint8_t raw = reader.U8();
  if (raw > kLastPort) {
    reader.Fail();
    return Port::kPressed;
  }
  return static_cast<Port>(raw);
}
}  // namespace

std::int32_t LedgeLine(const ProjectDocument& document) noexcept {
  return document.board_height * kFinePerMacro;
}

std::int32_t FloorLine(const ProjectDocument& document) noexcept {
  const PlacedPart* const catcher =
      FindPart(document, FindPartOfKind(document, PartKind::kCatcher));
  return catcher == nullptr ? 0 : catcher->y;
}

const PlacedPart* FindPart(const ProjectDocument& document,
                           EntityId entity) noexcept {
  const auto found = std::ranges::find(document.parts, entity, &PlacedPart::id);
  return found == document.parts.end() ? nullptr : &*found;
}

EntityId FindPartOfKind(const ProjectDocument& document,
                        PartKind kind) noexcept {
  const auto found = std::ranges::find(document.parts, kind, &PlacedPart::kind);
  return found == document.parts.end() ? 0 : found->id;
}

Reason Validate(const ProjectDocument& document) {
  for (const auto check : {ValidateCounts, ValidateIds, ValidateLayout,
                           ValidateLinks, ValidateDevices}) {
    const Reason reason = check(document);
    if (reason != Reason::kOk) {
      return reason;
    }
  }
  return Reason::kOk;
}

ProjectDocument BlankProject(std::string name) {
  ProjectDocument document;
  document.name = std::move(name);
  const std::int32_t ledge = LedgeLine(document);
  const std::int32_t dropper_x = 3 * kFinePerMacro;
  document.parts.push_back(PlacedPart{
      .id = 1,
      .kind = PartKind::kDropper,
      .x = dropper_x,
      .y = ledge - kFinePerMacro,
      .params = DefaultParams(PartKind::kDropper),
      .label = {},
  });
  // Centered beneath the dropper's mouth.
  document.parts.push_back(PlacedPart{
      .id = 2,
      .kind = PartKind::kCatcher,
      .x = dropper_x - (kFinePerMacro / 2),
      .y = 0,
      .params = DefaultParams(PartKind::kCatcher),
      .label = {},
  });
  document.next_id = 3;
  return document;
}

std::vector<std::uint8_t> Encode(const ProjectDocument& document) {
  ByteWriter writer;
  writer.U32(kMagic);
  writer.U16(kProjectSchema);
  writer.Text(document.name);
  writer.I32(document.board_width);
  writer.I32(document.board_height);
  writer.U32(document.next_id);
  writer.U32(static_cast<std::uint32_t>(document.parts.size()));
  for (const PlacedPart& part : document.parts) {
    writer.U32(part.id);
    writer.U8(static_cast<std::uint8_t>(part.kind));
    writer.I32(part.x);
    writer.I32(part.y);
    WriteParams(writer, part.params);
    writer.Text(part.label);
  }
  writer.U32(static_cast<std::uint32_t>(document.links.size()));
  for (const Link& link : document.links) {
    writer.U32(link.id);
    writer.U32(link.from.part);
    writer.U8(static_cast<std::uint8_t>(link.from.port));
    writer.U32(link.to.part);
    writer.U8(static_cast<std::uint8_t>(link.to.port));
  }
  writer.U32(static_cast<std::uint32_t>(document.devices.size()));
  for (const Device& device : document.devices) {
    writer.U32(device.id);
    writer.Text(device.label);
    writer.U8(static_cast<std::uint8_t>(device.function));
    writer.U32(static_cast<std::uint32_t>(device.members.size()));
    for (const EntityId member : device.members) {
      writer.U32(member);
    }
  }
  return writer.Take();
}

DecodeResult Decode(std::span<const std::uint8_t> bytes) {
  DecodeResult result;
  if (bytes.size() > kMaxProjectBytes) {
    return result;
  }
  ByteReader reader(bytes);
  if (reader.U32() != kMagic || reader.U16() != kProjectSchema) {
    return result;
  }
  ProjectDocument& document = result.document;
  document.name = reader.Text(kMaxLabelBytes);
  document.board_width = reader.I32();
  document.board_height = reader.I32();
  document.next_id = reader.U32();
  const std::size_t part_count = reader.Count(kMaxParts);
  for (std::size_t index = 0; index < part_count && !reader.Failed(); ++index) {
    PlacedPart part;
    part.id = reader.U32();
    part.kind = ReadKind(reader);
    part.x = reader.I32();
    part.y = reader.I32();
    part.params = ReadParams(reader);
    part.label = reader.Text(kMaxLabelBytes);
    document.parts.push_back(std::move(part));
  }
  const std::size_t link_count = reader.Count(kMaxLinks);
  for (std::size_t index = 0; index < link_count && !reader.Failed(); ++index) {
    Link link;
    link.id = reader.U32();
    link.from.part = reader.U32();
    link.from.port = ReadPort(reader);
    link.to.part = reader.U32();
    link.to.port = ReadPort(reader);
    document.links.push_back(link);
  }
  const std::size_t device_count = reader.Count(kMaxDevices);
  for (std::size_t index = 0; index < device_count && !reader.Failed();
       ++index) {
    Device device;
    device.id = reader.U32();
    device.label = reader.Text(kMaxLabelBytes);
    const std::uint8_t function = reader.U8();
    if (!IsKnownFunction(function)) {
      return DecodeResult{};
    }
    device.function = static_cast<DeviceFunction>(function);
    const std::size_t members = reader.Count(kMaxParts);
    for (std::size_t member = 0; member < members; ++member) {
      device.members.push_back(reader.U32());
    }
    document.devices.push_back(std::move(device));
  }
  if (!reader.Finished()) {
    return DecodeResult{};
  }
  result.reason = Validate(document);
  return result;
}

Sha256Digest Digest(const ProjectDocument& document) {
  return Sha256(Encode(document));
}

EditResult ApplyEdit(ProjectDocument& document, const Edit& edit) {
  ProjectDocument next = document;
  EditResult result;
  result.reason = Mutate(next, edit, result.created);
  if (result.reason == Reason::kOk) {
    result.reason = Validate(next);
  }
  if (result.reason != Reason::kOk) {
    return EditResult{.reason = result.reason, .created = 0};
  }
  document = std::move(next);
  return result;
}

EditResult Editor::Apply(const Edit& edit) {
  if (run_active_) {
    return EditResult{.reason = Reason::kRunActive, .created = 0};
  }
  ProjectDocument before = document_;
  const EditResult result = ApplyEdit(document_, edit);
  if (result.reason == Reason::kOk) {
    if (undo_.size() == kHistory) {
      undo_.erase(undo_.begin());
    }
    undo_.push_back(std::move(before));
    redo_.clear();
    ++revision_;
  }
  return result;
}

Reason Editor::Undo() {
  if (run_active_) {
    return Reason::kRunActive;
  }
  if (undo_.empty()) {
    return Reason::kNothingToUndo;
  }
  redo_.push_back(std::move(document_));
  document_ = std::move(undo_.back());
  undo_.pop_back();
  ++revision_;
  return Reason::kOk;
}

Reason Editor::Redo() {
  if (run_active_) {
    return Reason::kRunActive;
  }
  if (redo_.empty()) {
    return Reason::kNothingToUndo;
  }
  undo_.push_back(std::move(document_));
  document_ = std::move(redo_.back());
  redo_.pop_back();
  ++revision_;
  return Reason::kOk;
}

}  // namespace pugo::core
