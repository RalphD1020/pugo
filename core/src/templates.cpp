#include "pugo/core/templates.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/project.hpp"

namespace pugo::core {
namespace {

struct Cell {
  std::int32_t x = 0;
  std::int32_t y = 0;
};

// Builds through apply_edit; an authored layout that ever stops validating
// fails the template tests loudly rather than shipping a broken Project.
class Builder {
 public:
  explicit Builder(std::string_view name)
      : document_(BlankProject(std::string(name))) {}

  void Move(EntityId part, Cell cell) {
    Edit edit;
    edit.kind = EditKind::kMovePart;
    edit.target = part;
    edit.x = cell.x;
    edit.y = cell.y;
    ApplyEdit(document_, edit);
  }

  void Params(EntityId part, const PartParams& params) {
    Edit edit;
    edit.kind = EditKind::kSetParams;
    edit.target = part;
    edit.params = params;
    ApplyEdit(document_, edit);
  }

  EntityId Place(PartKind kind, Cell cell, const PartParams& params,
                 std::string_view label) {
    Edit edit;
    edit.kind = EditKind::kPlacePart;
    edit.part_kind = kind;
    edit.x = cell.x;
    edit.y = cell.y;
    edit.params = params;
    edit.label = std::string(label);
    return ApplyEdit(document_, edit).created;
  }

  void AddLink(PortRef source, PortRef target) {
    Edit edit;
    edit.kind = EditKind::kAddLink;
    edit.from = source;
    edit.to = target;
    ApplyEdit(document_, edit);
  }

  void AddDevice(std::string_view label, DeviceFunction function,
                 std::vector<EntityId> members) {
    Edit edit;
    edit.kind = EditKind::kCreateDevice;
    edit.label = std::string(label);
    edit.function = function;
    edit.members = std::move(members);
    ApplyEdit(document_, edit);
  }

  [[nodiscard]] ProjectDocument Take() { return std::move(document_); }

 private:
  ProjectDocument document_;
};

constexpr EntityId kDropper = 1;
constexpr EntityId kCatcher = 2;

struct Clicker {
  EntityId button = 0;
  EntityId counter = 0;
  EntityId display = 0;
};

// Panels on the right, clear of the journey's fall lines.
Clicker AddClicker(Builder& builder) {
  const Clicker clicker{
      .button = builder.Place(PartKind::kButton, {.x = 84, .y = 40},
                              DefaultParams(PartKind::kButton), "Tap"),
      .counter = builder.Place(PartKind::kCounter, {.x = 60, .y = 40},
                               DefaultParams(PartKind::kCounter), ""),
      .display = builder.Place(PartKind::kDisplay, {.x = 60, .y = 60},
                               DefaultParams(PartKind::kDisplay), "Count"),
  };
  builder.AddLink({.part = clicker.button, .port = Port::kPressed},
                  {.part = clicker.counter, .port = Port::kIncrement});
  builder.AddLink({.part = clicker.counter, .port = Port::kCount},
                  {.part = clicker.display, .port = Port::kValue});
  return clicker;
}

// Pugo on the ledge at x 12. The egg falls ~180 mm onto a padded four-macro
// ramp (the liner takes ~14/15 of the impact work, PE §5.8a), rolls down and
// drops ~36 mm into the padded catcher beyond the ramp's low end.
EntityId AddJourney(Builder& builder, bool cycling) {
  PartParams dropper = DefaultParams(PartKind::kDropper);
  dropper.auto_release = cycling;
  builder.Move(kDropper, {.x = 12, .y = 84});
  builder.Params(kDropper, dropper);
  builder.Move(kCatcher, {.x = 62, .y = 0});
  PartParams ramp = DefaultParams(PartKind::kRamp);
  ramp.length_macros = 4;
  ramp.drop = 3;
  ramp.padded = true;
  return builder.Place(PartKind::kRamp, {.x = 12, .y = 12}, ramp, "");
}

void LittleClicker(Builder& builder) {
  const Clicker clicker = AddClicker(builder);
  builder.AddDevice("Little Clicker", DeviceFunction::kCounter,
                    {clicker.button, clicker.counter, clicker.display});
}

void LittleJourney(Builder& builder) {
  const EntityId ramp = AddJourney(builder, false);
  builder.AddDevice("Little Journey", DeviceFunction::kJourney,
                    {kDropper, ramp, kCatcher});
}

// A running journey that the clicker also counts (mixed-source Little Clicker).
// Automatic counting is powered automation: the catcher's harvester winds the
// reserve with the master payload's captured descent and every machine-driven
// index draws its work from it. Manual clicks need no power.
void Starter(Builder& builder) {
  const EntityId ramp = AddJourney(builder, true);
  const Clicker clicker = AddClicker(builder);
  const EntityId reserve =
      builder.Place(PartKind::kReservoir, {.x = 30, .y = 48},
                    DefaultParams(PartKind::kReservoir), "Main reserve");
  builder.AddLink({.part = kCatcher, .port = Port::kHarvest},
                  {.part = reserve, .port = Port::kCharge});
  builder.AddLink({.part = reserve, .port = Port::kSupply},
                  {.part = clicker.counter, .port = Port::kPower});
  builder.AddLink({.part = kCatcher, .port = Port::kAccepted},
                  {.part = clicker.counter, .port = Port::kIncrement});
  builder.AddDevice("Little Journey", DeviceFunction::kJourney,
                    {kDropper, ramp, kCatcher});
  builder.AddDevice(
      "Little Clicker", DeviceFunction::kCounter,
      {clicker.button, clicker.counter, clicker.display, reserve});
}

}  // namespace

ProjectDocument MakeTemplate(TemplateId template_id, std::string_view name) {
  Builder builder(name);
  switch (template_id) {
    case TemplateId::kBlank:
      break;
    case TemplateId::kLittleClicker:
      LittleClicker(builder);
      break;
    case TemplateId::kLittleJourney:
      LittleJourney(builder);
      break;
    default:
      Starter(builder);
      break;
  }
  return builder.Take();
}

}  // namespace pugo::core
