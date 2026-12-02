// Project document: every validation rule, atomic edits, canonical bytes,
// untrusted decode and undo/redo history (EDA-09, EDIT-EVT-01, INSPECT-01).
//
// See also: core/include/pugo/core/project.hpp

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "harness.hpp"
#include "pugo/core/catalog.hpp"
#include "pugo/core/codec.hpp"
#include "pugo/core/project.hpp"
#include "suites.hpp"

namespace {

using pugo::core::Device;
using pugo::core::Edit;
using pugo::core::EditKind;
using pugo::core::Editor;
using pugo::core::EntityId;
using pugo::core::Link;
using pugo::core::PartKind;
using pugo::core::PartParams;
using pugo::core::Port;
using pugo::core::ProjectDocument;
using pugo::core::Reason;
using pugo::test::Case;
using pugo::test::Context;

// Blank project: board 8x8 macros (96 fine cells), ledge at 96, dropper at
// x 36..48 / y 84..96, catcher at x 30..54 / y 0..12.
ProjectDocument Blank() { return pugo::core::BlankProject("Test"); }

struct Cell {
  std::int32_t x = 0;
  std::int32_t y = 0;
};

Edit Place(PartKind kind, Cell cell) {
  Edit edit;
  edit.kind = EditKind::kPlacePart;
  edit.part_kind = kind;
  edit.x = cell.x;
  edit.y = cell.y;
  edit.params = pugo::core::DefaultParams(kind);
  return edit;
}

Edit MakeLinkEdit(EntityId from_part, Port from_port, EntityId to_part,
                  Port to_port) {
  Edit edit;
  edit.kind = EditKind::kAddLink;
  edit.from = {.part = from_part, .port = from_port};
  edit.to = {.part = to_part, .port = to_port};
  return edit;
}

Edit Targeted(EditKind kind, EntityId target) {
  Edit edit;
  edit.kind = kind;
  edit.target = target;
  return edit;
}

EntityId Add(Context& ctx, ProjectDocument& document, const Edit& edit) {
  const auto result = pugo::core::ApplyEdit(document, edit);
  ctx.Check(result.reason == Reason::kOk, "fixture edit accepted");
  return result.created;
}

Reason WithPart(PartKind kind, Cell cell, const PartParams& params) {
  ProjectDocument document = Blank();
  Edit edit = Place(kind, cell);
  edit.params = params;
  return pugo::core::ApplyEdit(document, edit).reason;
}

void BlankProjectIsValid(Context& ctx) {
  const ProjectDocument document = Blank();
  ctx.Check(pugo::core::Validate(document) == Reason::kOk,
            "blank project validates");
  ctx.Check(pugo::core::LedgeLine(document) == 96, "ledge is the board top");
  ctx.Check(pugo::core::FloorLine(document) == 0, "catcher base is the floor");
  ctx.Check(pugo::core::FindPartOfKind(document, PartKind::kDropper) == 1U,
            "dropper id");
  ctx.Check(pugo::core::FindPartOfKind(document, PartKind::kRamp) == 0U,
            "no ramp yet");
  ctx.Check(pugo::core::FindPart(document, 99) == nullptr, "unknown id");
}

void BoardAndLimits(Context& ctx) {
  for (const auto [width, height] : std::array<std::array<std::int32_t, 2>, 4>{
           {{3, 8}, {17, 8}, {8, 3}, {8, 17}}}) {
    ProjectDocument document = Blank();
    document.board_width = width;
    document.board_height = height;
    ctx.Check(pugo::core::Validate(document) == Reason::kBoardSize,
              "board size bounded");
  }
  ProjectDocument parts = Blank();
  parts.parts.resize(pugo::core::kMaxParts + 1);
  ctx.Check(pugo::core::Validate(parts) == Reason::kLimit, "part limit");
  ProjectDocument links = Blank();
  links.links.resize(pugo::core::kMaxLinks + 1);
  ctx.Check(pugo::core::Validate(links) == Reason::kLimit, "link limit");
  ProjectDocument devices = Blank();
  devices.devices.resize(pugo::core::kMaxDevices + 1);
  ctx.Check(pugo::core::Validate(devices) == Reason::kLimit, "device limit");
}

void LabelsAreBounded(Context& ctx) {
  const std::string too_long(pugo::core::kMaxLabelBytes + 1, 'x');
  ProjectDocument named = Blank();
  named.name = too_long;
  ctx.Check(pugo::core::Validate(named) == Reason::kLabelTooLong,
            "project name bounded");
  ProjectDocument part = Blank();
  part.parts[0].label = too_long;
  ctx.Check(pugo::core::Validate(part) == Reason::kLabelTooLong,
            "part label bounded");
  ProjectDocument device = Blank();
  device.devices.push_back(Device{.id = 3, .label = too_long, .members = {1}});
  device.next_id = 4;
  ctx.Check(pugo::core::Validate(device) == Reason::kLabelTooLong,
            "device label bounded");
}

void RequiresOneDropperAndOneCatcher(Context& ctx) {
  ProjectDocument none = Blank();
  none.parts.erase(none.parts.begin());
  ctx.Check(pugo::core::Validate(none) == Reason::kRequiresOneDropper,
            "missing dropper");
  ctx.Check(pugo::core::FloorLine(none) == 0,
            "floor defaults to the board bottom");
  ProjectDocument second = Blank();
  ctx.Check(pugo::core::ApplyEdit(second,
                                  Place(PartKind::kDropper, {.x = 0, .y = 84}))
                    .reason == Reason::kRequiresOneDropper,
            "second dropper rejected");
  ProjectDocument no_catcher = Blank();
  no_catcher.parts.pop_back();
  ctx.Check(pugo::core::Validate(no_catcher) == Reason::kRequiresOneCatcher,
            "missing catcher");
  ProjectDocument no_floor = Blank();
  no_floor.parts.erase(no_floor.parts.begin() + 1);
  ctx.Check(pugo::core::FloorLine(no_floor) == 0, "no catcher means floor 0");
}

void IdentifiersAreUniqueAndInRange(Context& ctx) {
  ProjectDocument duplicate = Blank();
  duplicate.parts[1].id = 1;
  ctx.Check(pugo::core::Validate(duplicate) == Reason::kDuplicateId,
            "duplicate id");
  ProjectDocument zero = Blank();
  zero.parts[0].id = 0;
  ctx.Check(pugo::core::Validate(zero) == Reason::kDuplicateId, "zero id");
  ProjectDocument beyond = Blank();
  beyond.next_id = 2;
  ctx.Check(pugo::core::Validate(beyond) == Reason::kDuplicateId,
            "id beyond next_id");
}

void RampParameters(Context& ctx) {
  PartParams params = pugo::core::DefaultParams(PartKind::kRamp);
  ctx.Check(WithPart(PartKind::kRamp, {.x = 0, .y = 40}, params) == Reason::kOk,
            "default ramp fits");
  params.length_macros = 0;
  ctx.Check(WithPart(PartKind::kRamp, {.x = 0, .y = 40}, params) ==
                Reason::kInvalidParams,
            "too short");
  params.length_macros = 9;
  ctx.Check(WithPart(PartKind::kRamp, {.x = 0, .y = 40}, params) ==
                Reason::kInvalidParams,
            "too long");
  params.length_macros = 2;
  params.drop = 5;
  ctx.Check(WithPart(PartKind::kRamp, {.x = 0, .y = 40}, params) ==
                Reason::kInvalidParams,
            "unapproved drop");
  params.drop = 3;
  params.auto_release = true;
  ctx.Check(WithPart(PartKind::kRamp, {.x = 0, .y = 40}, params) ==
                Reason::kInvalidParams,
            "no auto ramp");
  params.auto_release = false;
  params.padded = true;
  params.mirrored = true;
  ctx.Check(WithPart(PartKind::kRamp, {.x = 0, .y = 40}, params) == Reason::kOk,
            "padded mirrored ramp");
}

void FixedPartParameters(Context& ctx) {
  const PartParams base = pugo::core::DefaultParams(PartKind::kButton);
  PartParams length = base;
  length.length_macros = 3;
  ctx.Check(WithPart(PartKind::kButton, {.x = 0, .y = 40}, length) ==
                Reason::kInvalidParams,
            "length fixed");
  PartParams drop = base;
  drop.drop = 0;
  ctx.Check(WithPart(PartKind::kButton, {.x = 0, .y = 40}, drop) ==
                Reason::kInvalidParams,
            "drop fixed");
  PartParams mirror = base;
  mirror.mirrored = true;
  ctx.Check(WithPart(PartKind::kButton, {.x = 0, .y = 40}, mirror) ==
                Reason::kInvalidParams,
            "no mirror");
  PartParams padded = base;
  padded.padded = true;
  ctx.Check(
      WithPart(PartKind::kButton, {.x = 0, .y = 40}, padded) == Reason::kOk,
      "a housed Component's enclosure may be padded");
  ProjectDocument soft_pugo = Blank();
  Edit pugo_pad = Targeted(EditKind::kSetParams, 1);
  pugo_pad.params = pugo::core::DefaultParams(PartKind::kDropper);
  pugo_pad.params.padded = true;
  ctx.Check(pugo::core::ApplyEdit(soft_pugo, pugo_pad).reason ==
                Reason::kInvalidParams,
            "Pugo's dropper has no padded faces");
  PartParams automatic = base;
  automatic.auto_release = true;
  ctx.Check(WithPart(PartKind::kButton, {.x = 0, .y = 40}, automatic) ==
                Reason::kInvalidParams,
            "no auto release");

  ProjectDocument document = Blank();
  Edit dropper = Targeted(EditKind::kSetParams, 1);
  dropper.params = pugo::core::DefaultParams(PartKind::kDropper);
  dropper.params.auto_release = true;
  ctx.Check(pugo::core::ApplyEdit(document, dropper).reason == Reason::kOk,
            "dropper may cycle");
  Edit catcher = Targeted(EditKind::kSetParams, 2);
  catcher.params = pugo::core::DefaultParams(PartKind::kCatcher);
  catcher.params.padded = false;
  ctx.Check(pugo::core::ApplyEdit(document, catcher).reason == Reason::kOk,
            "catcher may be bare");
}

void UntrustedEditsAreRejected(Context& ctx) {
  ctx.Check(pugo::core::IsKnownEdit(0) && pugo::core::IsKnownEdit(10),
            "known edit kinds");
  ctx.Check(!pugo::core::IsKnownEdit(11) && !pugo::core::IsKnownEdit(255),
            "unknown edit kinds");
  ctx.Check(!pugo::core::IsKnownKind(99), "unknown part kind");
}

void CounterStepsAndRunLock(Context& ctx) {
  PartParams batch = pugo::core::DefaultParams(PartKind::kCounter);
  batch.step = 5;
  ctx.Check(
      WithPart(PartKind::kCounter, {.x = 0, .y = 40}, batch) == Reason::kOk,
      "+5 batch counter");
  batch.step = 3;
  ctx.Check(WithPart(PartKind::kCounter, {.x = 0, .y = 40}, batch) ==
                Reason::kInvalidParams,
            "unapproved step");
  PartParams button = pugo::core::DefaultParams(PartKind::kButton);
  button.step = 2;
  ctx.Check(WithPart(PartKind::kButton, {.x = 0, .y = 40}, button) ==
                Reason::kInvalidParams,
            "only counters batch");

  Editor editor(Blank());
  editor.Apply(Place(PartKind::kButton, {.x = 0, .y = 40}));
  editor.SetRunActive(true);
  ctx.Check(editor.RunActive(), "running");
  ctx.Check(editor.Apply(Place(PartKind::kButton, {.x = 12, .y = 40})).reason ==
                Reason::kRunActive,
            "construction locked while running");
  ctx.Check(editor.Undo() == Reason::kRunActive &&
                editor.Redo() == Reason::kRunActive,
            "history locked too");
  ctx.Check(editor.Document().parts.size() == 3 && editor.Revision() == 1,
            "nothing changed");
  editor.SetRunActive(false);
  ctx.Check(editor.Undo() == Reason::kOk, "paused: editing resumes");
}

void LayoutRules(Context& ctx) {
  const PartParams button = pugo::core::DefaultParams(PartKind::kButton);
  ctx.Check(WithPart(PartKind::kButton, {.x = -1, .y = 40}, button) ==
                Reason::kOutOfBounds,
            "left edge");
  ctx.Check(WithPart(PartKind::kButton, {.x = 0, .y = -1}, button) ==
                Reason::kOutOfBounds,
            "bottom edge");
  ctx.Check(WithPart(PartKind::kButton, {.x = 85, .y = 40}, button) ==
                Reason::kOutOfBounds,
            "right edge");
  ctx.Check(WithPart(PartKind::kButton, {.x = 0, .y = 85}, button) ==
                Reason::kOutOfBounds,
            "above ledge");

  ProjectDocument dropper = Blank();
  Edit lower = Targeted(EditKind::kMovePart, 1);
  lower.x = 36;
  lower.y = 70;
  ctx.Check(pugo::core::ApplyEdit(dropper, lower).reason ==
                Reason::kDropperNotOnLedge,
            "dropper hangs from the ledge");

  ProjectDocument catcher = Blank();
  Edit raise = Targeted(EditKind::kMovePart, 2);
  raise.x = 60;
  raise.y = 73;
  ctx.Check(
      pugo::core::ApplyEdit(catcher, raise).reason == Reason::kCatcherTooHigh,
      "catcher stays below the dropper row");

  ProjectDocument floored = Blank();
  Edit lift = Targeted(EditKind::kMovePart, 2);
  lift.x = 30;
  lift.y = 24;
  ctx.Check(pugo::core::ApplyEdit(floored, lift).reason == Reason::kOk,
            "catcher moves the floor");
  ctx.Check(pugo::core::FloorLine(floored) == 24, "floor follows the catcher");
  ctx.Check(pugo::core::ApplyEdit(floored,
                                  Place(PartKind::kButton, {.x = 0, .y = 10}))
                    .reason == Reason::kBelowFloor,
            "nothing below the floor");

  ProjectDocument crowded = Blank();
  Add(ctx, crowded, Place(PartKind::kButton, {.x = 0, .y = 40}));
  ctx.Check(pugo::core::ApplyEdit(crowded,
                                  Place(PartKind::kButton, {.x = 6, .y = 46}))
                    .reason == Reason::kOverlap,
            "overlapping parts rejected");
  ctx.Check(pugo::core::ApplyEdit(crowded,
                                  Place(PartKind::kButton, {.x = 12, .y = 40}))
                    .reason == Reason::kOk,
            "adjacent parts accepted");
}

void LinkRules(Context& ctx) {
  ProjectDocument document = Blank();
  const EntityId button =
      Add(ctx, document, Place(PartKind::kButton, {.x = 0, .y = 40}));
  const EntityId counter =
      Add(ctx, document, Place(PartKind::kCounter, {.x = 0, .y = 60}));
  const EntityId display =
      Add(ctx, document, Place(PartKind::kDisplay, {.x = 60, .y = 60}));
  const EntityId second_button =
      Add(ctx, document, Place(PartKind::kButton, {.x = 60, .y = 40}));
  const EntityId second_counter =
      Add(ctx, document, Place(PartKind::kCounter, {.x = 60, .y = 20}));
  const auto try_link = [&](EntityId from_part, Port from_port,
                            EntityId to_part, Port to_port) {
    ProjectDocument copy = document;
    return pugo::core::ApplyEdit(
               copy, MakeLinkEdit(from_part, from_port, to_part, to_port))
        .reason;
  };
  ctx.Check(try_link(99, Port::kPressed, counter, Port::kIncrement) ==
                Reason::kUnknownEntity,
            "unknown source");
  ctx.Check(try_link(button, Port::kPressed, 99, Port::kIncrement) ==
                Reason::kUnknownEntity,
            "unknown target");
  ctx.Check(try_link(counter, Port::kCount, counter, Port::kIncrement) ==
                Reason::kInvalidLink,
            "no self link");
  ctx.Check(try_link(button, Port::kCount, counter, Port::kIncrement) ==
                Reason::kInvalidLink,
            "source lacks the port");
  ctx.Check(try_link(button, Port::kPressed, counter, Port::kValue) ==
                Reason::kInvalidLink,
            "target lacks the port");
  ctx.Check(try_link(counter, Port::kIncrement, second_counter, Port::kReset) ==
                Reason::kInvalidLink,
            "an input cannot drive");
  ctx.Check(
      try_link(counter, Port::kCount, display, Port::kValue) == Reason::kOk,
      "value link");
  ctx.Check(try_link(button, Port::kPressed, display, Port::kValue) ==
                Reason::kInvalidLink,
            "event cannot feed a value input");
  ctx.Check(try_link(second_counter, Port::kCount, counter, Port::kCount) ==
                Reason::kInvalidLink,
            "an output cannot receive");

  Add(ctx, document,
      MakeLinkEdit(second_button, Port::kPressed, counter, Port::kReset));
  Add(ctx, document,
      MakeLinkEdit(button, Port::kPressed, counter, Port::kIncrement));
  ctx.Check(try_link(button, Port::kPressed, counter, Port::kIncrement) ==
                Reason::kDuplicateLink,
            "duplicate link");
  ctx.Check(try_link(second_button, Port::kPressed, counter,
                     Port::kIncrement) == Reason::kOk,
            "events may merge into one input");
  Add(ctx, document,
      MakeLinkEdit(counter, Port::kCount, display, Port::kValue));
  ctx.Check(try_link(second_counter, Port::kCount, display, Port::kValue) ==
                Reason::kInputTaken,
            "a value input has one source");
}

void DeviceRules(Context& ctx) {
  ProjectDocument document = Blank();
  const EntityId button =
      Add(ctx, document, Place(PartKind::kButton, {.x = 0, .y = 40}));
  Edit create = Targeted(EditKind::kCreateDevice, 0);
  create.label = "Little Clicker";
  create.members = {button};
  const EntityId device = Add(ctx, document, create);
  ctx.Check(document.devices.size() == 1 &&
                document.devices[0].label == "Little Clicker",
            "device created");
  ctx.Check(
      pugo::core::ApplyEdit(document, create).reason == Reason::kInvalidDevice,
      "a part belongs to one device");
  Edit empty = create;
  empty.members.clear();
  ctx.Check(
      pugo::core::ApplyEdit(document, empty).reason == Reason::kInvalidDevice,
      "devices have members");
  Edit unknown = create;
  unknown.members = {99};
  ctx.Check(
      pugo::core::ApplyEdit(document, unknown).reason == Reason::kInvalidDevice,
      "members exist");

  Edit rename = Targeted(EditKind::kRenameDevice, device);
  rename.label = "My Clicker";
  Add(ctx, document, rename);
  ctx.Check(document.devices[0].label == "My Clicker", "device renamed");
  ctx.Check(
      pugo::core::ApplyEdit(document, Targeted(EditKind::kRenameDevice, 99))
              .reason == Reason::kUnknownEntity,
      "unknown device");
  Add(ctx, document, Targeted(EditKind::kDissolveDevice, device));
  ctx.Check(document.devices.empty(), "device dissolved, parts kept");
  ctx.Check(document.parts.size() == 3, "dissolving keeps the parts");

  // A functional contract qualifies only when the members can perform it.
  Edit counting = create;
  counting.function = pugo::core::DeviceFunction::kCounter;
  ctx.Check(pugo::core::ApplyEdit(document, counting).reason ==
                Reason::kInvalidDevice,
            "a button alone is not a counter");
  const EntityId counter =
      Add(ctx, document, Place(PartKind::kCounter, {.x = 24, .y = 40}));
  counting.members = {button, counter};
  ctx.Check(pugo::core::ApplyEdit(document, counting).reason == Reason::kOk,
            "with a counter it counts");
  Edit journey = Targeted(EditKind::kCreateDevice, 0);
  journey.label = "Journey";
  journey.function = pugo::core::DeviceFunction::kJourney;
  journey.members = {1};
  ctx.Check(
      pugo::core::ApplyEdit(document, journey).reason == Reason::kInvalidDevice,
      "a journey needs both Pugo and the catcher");
  journey.members = {2};
  ctx.Check(
      pugo::core::ApplyEdit(document, journey).reason == Reason::kInvalidDevice,
      "a catcher alone is not a journey");
  journey.members = {1, 2};
  ctx.Check(pugo::core::ApplyEdit(document, journey).reason == Reason::kOk,
            "Pugo plus the catcher make a journey");
}

void PartEdits(Context& ctx) {
  ProjectDocument document = Blank();
  const EntityId button =
      Add(ctx, document, Place(PartKind::kButton, {.x = 0, .y = 40}));
  const EntityId counter =
      Add(ctx, document, Place(PartKind::kCounter, {.x = 0, .y = 60}));
  Add(ctx, document,
      MakeLinkEdit(button, Port::kPressed, counter, Port::kIncrement));
  Edit group = Targeted(EditKind::kCreateDevice, 0);
  group.members = {button};
  Add(ctx, document, group);

  Edit move = Targeted(EditKind::kMovePart, button);
  move.x = 12;
  move.y = 30;
  Add(ctx, document, move);
  ctx.Check(pugo::core::FindPart(document, button)->x == 12, "moved");
  Edit rename = Targeted(EditKind::kRenamePart, button);
  rename.label = "Tap me";
  Add(ctx, document, rename);
  ctx.Check(pugo::core::FindPart(document, button)->label == "Tap me",
            "renamed");
  Edit project = Targeted(EditKind::kRenameProject, 0);
  project.label = "Morning";
  Add(ctx, document, project);
  ctx.Check(document.name == "Morning", "project renamed");

  ctx.Check(pugo::core::ApplyEdit(document, Targeted(EditKind::kMovePart, 99))
                    .reason == Reason::kUnknownEntity,
            "unknown part");
  ctx.Check(pugo::core::ApplyEdit(document, Targeted(EditKind::kRemovePart, 99))
                    .reason == Reason::kUnknownEntity,
            "unknown removal");
  ctx.Check(pugo::core::ApplyEdit(document, Targeted(EditKind::kRemovePart, 1))
                    .reason == Reason::kProtectedPart,
            "dropper is permanent");
  ctx.Check(pugo::core::ApplyEdit(document, Targeted(EditKind::kRemovePart, 2))
                    .reason == Reason::kProtectedPart,
            "catcher is permanent");

  Add(ctx, document, Targeted(EditKind::kRemovePart, button));
  ctx.Check(document.links.empty(), "removing a part removes its links");
  ctx.Check(document.devices.empty(), "an emptied device dissolves");

  ProjectDocument targets = Blank();
  const EntityId first_button =
      Add(ctx, targets, Place(PartKind::kButton, {.x = 0, .y = 40}));
  const EntityId first_counter =
      Add(ctx, targets, Place(PartKind::kCounter, {.x = 0, .y = 60}));
  const EntityId other_button =
      Add(ctx, targets, Place(PartKind::kButton, {.x = 60, .y = 40}));
  const EntityId kept_counter =
      Add(ctx, targets, Place(PartKind::kCounter, {.x = 60, .y = 60}));
  Add(ctx, targets,
      MakeLinkEdit(first_button, Port::kPressed, first_counter,
                   Port::kIncrement));
  Add(ctx, targets,
      MakeLinkEdit(other_button, Port::kPressed, kept_counter,
                   Port::kIncrement));
  Add(ctx, targets, Targeted(EditKind::kRemovePart, first_counter));
  ctx.Check(
      targets.links.size() == 1 && targets.links[0].to.part == kept_counter,
      "removing a link target removes only its links");

  const auto wire = pugo::core::ApplyEdit(
      document, MakeLinkEdit(counter, Port::kCount, counter, Port::kCount));
  ctx.Check(wire.reason == Reason::kInvalidLink && wire.created == 0,
            "rejected link never assigns an id");
  ProjectDocument linked = Blank();
  const EntityId other_counter =
      Add(ctx, linked, Place(PartKind::kCounter, {.x = 0, .y = 60}));
  const EntityId display =
      Add(ctx, linked, Place(PartKind::kDisplay, {.x = 60, .y = 60}));
  const EntityId value =
      Add(ctx, linked,
          MakeLinkEdit(other_counter, Port::kCount, display, Port::kValue));
  Add(ctx, linked, Targeted(EditKind::kRemoveLink, value));
  ctx.Check(linked.links.empty(), "link removed");
  ctx.Check(
      pugo::core::ApplyEdit(linked, Targeted(EditKind::kRemoveLink, value))
              .reason == Reason::kUnknownEntity,
      "unknown link");
}

void CanonicalRoundTrip(Context& ctx) {
  ProjectDocument document = Blank();
  const EntityId counter =
      Add(ctx, document, Place(PartKind::kCounter, {.x = 0, .y = 60}));
  const EntityId display =
      Add(ctx, document, Place(PartKind::kDisplay, {.x = 60, .y = 60}));
  Add(ctx, document,
      MakeLinkEdit(counter, Port::kCount, display, Port::kValue));
  Edit group = Targeted(EditKind::kCreateDevice, 0);
  group.label = "Tally";
  group.members = {counter, display};
  Add(ctx, document, group);

  const std::vector<std::uint8_t> bytes = pugo::core::Encode(document);
  const auto decoded = pugo::core::Decode(bytes);
  ctx.Check(decoded.reason == Reason::kOk, "decodes");
  ctx.Check(pugo::core::Encode(decoded.document) == bytes,
            "re-encodes byte-identically");
  ctx.Check(
      pugo::core::Digest(decoded.document) == pugo::core::Digest(document),
      "same digest");
  ctx.Check(pugo::core::Digest(document) != pugo::core::Digest(Blank()),
            "content changes digest");
}

std::vector<std::uint8_t> Corrupt(std::vector<std::uint8_t> bytes,
                                  std::size_t offset, std::uint8_t value) {
  bytes[offset] = value;
  return bytes;
}

void RejectsUntrustedBytes(Context& ctx) {
  const std::vector<std::uint8_t> good = pugo::core::Encode(Blank());
  ctx.Check(pugo::core::Decode(
                std::vector<std::uint8_t>(pugo::core::kMaxProjectBytes + 1))
                    .reason == Reason::kMalformed,
            "oversized input");
  ctx.Check(
      pugo::core::Decode(Corrupt(good, 0, 0)).reason == Reason::kMalformed,
      "bad magic");
  ctx.Check(
      pugo::core::Decode(Corrupt(good, 4, 9)).reason == Reason::kMalformed,
      "bad schema");
  // Name "Test": header 6 + text 4+4, board 8, next_id 4, count 4 → first part
  // at 30.
  ctx.Check(
      pugo::core::Decode(Corrupt(good, 34, 77)).reason == Reason::kMalformed,
      "unknown part kind");
  std::vector<std::uint8_t> truncated = good;
  truncated.pop_back();
  ctx.Check(pugo::core::Decode(truncated).reason == Reason::kMalformed,
            "truncated");
  std::vector<std::uint8_t> trailing = good;
  trailing.push_back(0);
  ctx.Check(pugo::core::Decode(trailing).reason == Reason::kMalformed,
            "trailing bytes");

  pugo::core::ByteWriter many;
  many.U32(0x4F475550U);
  many.U16(pugo::core::kProjectSchema);
  many.Text("x");
  many.I32(8);
  many.I32(8);
  many.U32(1);
  many.U32(static_cast<std::uint32_t>(pugo::core::kMaxParts + 1));
  ctx.Check(pugo::core::Decode(many.Bytes()).reason == Reason::kMalformed,
            "count bounded");

  ProjectDocument linked = Blank();
  linked.links.push_back(Link{
      .id = 3,
      .from = {.part = 1, .port = Port::kReleased},
      .to = {.part = 2, .port = Port::kReleased},
  });
  linked.links.push_back(Link{
      .id = 4,
      .from = {.part = 1, .port = Port::kReleased},
      .to = {.part = 2, .port = Port::kAccepted},
  });
  linked.devices.push_back(Device{.id = 5, .label = "d", .members = {1}});
  linked.next_id = 6;
  std::vector<std::uint8_t> bad_port = pugo::core::Encode(linked);
  // First link's to.port: skip the second link (14 bytes), then device count,
  // id, label length, "d", function, member count, member (22 bytes).
  const std::size_t link_port = bad_port.size() - 22 - 14 - 1;
  ctx.Check(pugo::core::Decode(Corrupt(bad_port, link_port, 200)).reason ==
                Reason::kMalformed,
            "unknown port");
  const std::size_t function_byte = bad_port.size() - 4 - 4 - 1;
  ctx.Check(pugo::core::Decode(Corrupt(bad_port, function_byte, 9)).reason ==
                Reason::kMalformed,
            "unknown device function");
  const auto invalid = pugo::core::Decode(bad_port);
  ctx.Check(invalid.reason == Reason::kInvalidLink,
            "decoded document is validated");

  ProjectDocument grouped = Blank();
  grouped.devices.push_back(
      Device{.id = 3,
             .label = std::string(pugo::core::kMaxLabelBytes + 1, 'x'),
             .members = {1}});
  grouped.devices.push_back(Device{.id = 4, .label = "ok", .members = {2}});
  grouped.next_id = 5;
  ctx.Check(pugo::core::Decode(pugo::core::Encode(grouped)).reason ==
                Reason::kMalformed,
            "oversized device label stops the decode");
}

void EditorHistory(Context& ctx) {
  Editor editor(Blank());
  ctx.Check(editor.Undo() == Reason::kNothingToUndo &&
                editor.Redo() == Reason::kNothingToUndo,
            "empty history");
  ctx.Check(editor.Apply(Place(PartKind::kButton, {.x = -5, .y = 0})).reason ==
                Reason::kOutOfBounds,
            "rejected edit");
  ctx.Check(editor.Revision() == 0 && !editor.CanUndo(),
            "rejection leaves no history");
  const auto placed = editor.Apply(Place(PartKind::kButton, {.x = 0, .y = 40}));
  ctx.Check(placed.reason == Reason::kOk && editor.Revision() == 1 &&
                editor.CanUndo(),
            "applied");
  ctx.Check(editor.Undo() == Reason::kOk && editor.Document().parts.size() == 2,
            "undone");
  ctx.Check(editor.CanRedo() && editor.Redo() == Reason::kOk, "redone");
  ctx.Check(editor.Document().parts.size() == 3 && editor.Revision() == 3,
            "redo restores");
  ctx.Check(editor.Undo() == Reason::kOk, "undo again");
  editor.Apply(Place(PartKind::kButton, {.x = 12, .y = 40}));
  ctx.Check(!editor.CanRedo(), "a fresh edit truncates redo");

  Editor bounded(Blank());
  for (std::int32_t step = 0; step < 70; ++step) {
    Edit rename = Targeted(EditKind::kRenameProject, 0);
    rename.label = std::to_string(step);
    bounded.Apply(rename);
  }
  std::size_t undone = 0;
  while (bounded.Undo() == Reason::kOk) {
    ++undone;
  }
  ctx.Check(undone == Editor::kHistory, "history is bounded");
  ctx.Check(bounded.Document().name == "5",
            "oldest snapshots are dropped first");
}

constexpr std::array<Case, 16> kCases = {
    {
        {.name = "untrusted_edits_are_rejected",
         .run = UntrustedEditsAreRejected},
        {.name = "counter_steps_and_run_lock", .run = CounterStepsAndRunLock},
        {.name = "blank_project_is_valid", .run = BlankProjectIsValid},
        {.name = "board_and_limits", .run = BoardAndLimits},
        {.name = "labels_are_bounded", .run = LabelsAreBounded},
        {
            .name = "requires_one_dropper_and_one_catcher",
            .run = RequiresOneDropperAndOneCatcher,
        },
        {.name = "identifiers_are_unique_and_in_range",
         .run = IdentifiersAreUniqueAndInRange},
        {.name = "ramp_parameters", .run = RampParameters},
        {.name = "fixed_part_parameters", .run = FixedPartParameters},
        {.name = "layout_rules", .run = LayoutRules},
        {.name = "link_rules", .run = LinkRules},
        {.name = "device_rules", .run = DeviceRules},
        {.name = "part_edits", .run = PartEdits},
        {.name = "canonical_round_trip", .run = CanonicalRoundTrip},
        {.name = "rejects_untrusted_bytes", .run = RejectsUntrustedBytes},
        {.name = "editor_history", .run = EditorHistory},
    },
};

}  // namespace

void pugo::tests::RunProject(pugo::test::Totals& totals) {
  pugo::test::RunSuite("Project", kCases, totals);
}
