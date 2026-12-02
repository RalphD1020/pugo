#include "convert.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "pugo/core/catalog.hpp"
#include "pugo/core/project.hpp"

namespace pugo::native {
namespace {

std::int64_t integer(const godot::Dictionary& source, const char* key,
                     std::int64_t fallback) {
  return source.has(key) ? static_cast<std::int64_t>(source[key]) : fallback;
}

bool flag(const godot::Dictionary& source, const char* key, bool fallback) {
  return source.has(key) ? static_cast<bool>(source[key]) : fallback;
}

std::string text(const godot::Dictionary& source, const char* key) {
  if (!source.has(key)) {
    return {};
  }
  const godot::CharString utf8 = static_cast<godot::String>(source[key]).utf8();
  return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

godot::String to_godot(const std::string& value) {
  return godot::String::utf8(value.c_str(), static_cast<int64_t>(value.size()));
}

}  // namespace

std::vector<std::uint8_t> to_bytes(const godot::PackedByteArray& bytes) {
  const std::span<const std::uint8_t> view(
      bytes.ptr(), static_cast<std::size_t>(bytes.size()));
  return {view.begin(), view.end()};
}

godot::PackedByteArray to_packed(std::span<const std::uint8_t> bytes) {
  godot::PackedByteArray packed;
  packed.resize(static_cast<int64_t>(bytes.size()));
  std::ranges::copy(bytes, packed.ptrw());
  return packed;
}

core::PartParams to_params(const godot::Dictionary& params) {
  const core::PartParams defaults;
  core::PartParams result;
  result.length_macros = static_cast<std::int32_t>(
      integer(params, "length", defaults.length_macros));
  result.drop =
      static_cast<std::int32_t>(integer(params, "drop", defaults.drop));
  result.mirrored = flag(params, "mirrored", defaults.mirrored);
  result.padded = flag(params, "padded", defaults.padded);
  result.auto_release = flag(params, "auto_release", defaults.auto_release);
  result.step =
      static_cast<std::int32_t>(integer(params, "step", defaults.step));
  return result;
}

godot::Dictionary from_params(const core::PartParams& params) {
  godot::Dictionary result;
  result["length"] = params.length_macros;
  result["drop"] = params.drop;
  result["mirrored"] = params.mirrored;
  result["padded"] = params.padded;
  result["auto_release"] = params.auto_release;
  result["step"] = params.step;
  return result;
}

bool known_kinds(const godot::Dictionary& edit) {
  const std::int64_t kind = integer(edit, "kind", 0);
  const std::int64_t part = integer(edit, "part_kind", 1);
  const std::int64_t last_port =
      static_cast<std::int64_t>(core::Port::kHarvest);
  const std::int64_t from_port = integer(edit, "from_port", 0);
  const std::int64_t to_port = integer(edit, "to_port", 0);
  const std::int64_t function = integer(edit, "function", 0);
  return kind >= 0 && kind <= 255 &&
         core::IsKnownEdit(static_cast<std::uint8_t>(kind)) && part >= 0 &&
         part <= 255 && core::IsKnownKind(static_cast<std::uint8_t>(part)) &&
         from_port >= 0 && from_port <= last_port && to_port >= 0 &&
         to_port <= last_port && function >= 0 && function <= 255 &&
         core::IsKnownFunction(static_cast<std::uint8_t>(function));
}

core::Edit to_edit(const godot::Dictionary& edit) {
  core::Edit result;
  result.kind = static_cast<core::EditKind>(integer(edit, "kind", 0));
  result.target = static_cast<core::EntityId>(integer(edit, "target", 0));
  result.part_kind = static_cast<core::PartKind>(integer(edit, "part_kind", 1));
  result.x = static_cast<std::int32_t>(integer(edit, "x", 0));
  result.y = static_cast<std::int32_t>(integer(edit, "y", 0));
  result.params = edit.has("params") ? to_params(edit["params"])
                                     : core::DefaultParams(result.part_kind);
  result.from = {
      .part = static_cast<core::EntityId>(integer(edit, "from", 0)),
      .port = static_cast<core::Port>(integer(edit, "from_port", 0)),
  };
  result.to = {
      .part = static_cast<core::EntityId>(integer(edit, "to", 0)),
      .port = static_cast<core::Port>(integer(edit, "to_port", 0)),
  };
  result.label = text(edit, "label");
  result.function =
      static_cast<core::DeviceFunction>(integer(edit, "function", 0));
  if (edit.has("members")) {
    const godot::Array members = edit["members"];
    for (int64_t index = 0; index < members.size(); ++index) {
      result.members.push_back(
          static_cast<core::EntityId>(static_cast<int64_t>(members[index])));
    }
  }
  return result;
}

godot::Dictionary describe(const core::ProjectDocument& document) {
  godot::Array parts;
  for (const core::PlacedPart& part : document.parts) {
    const core::Rect box = core::Bounds(part.kind, part.params);
    godot::PackedInt32Array rects;
    for (const core::Rect& rect : core::Footprint(part.kind, part.params)) {
      rects.append(rect.x);
      rects.append(rect.y);
      rects.append(rect.w);
      rects.append(rect.h);
    }
    godot::Dictionary entry;
    entry["id"] = part.id;
    entry["kind"] = static_cast<int>(part.kind);
    const std::string_view code = core::CatalogCode(part.kind);
    entry["code"] =
        godot::String::utf8(code.data(), static_cast<int64_t>(code.size()));
    entry["x"] = part.x;
    entry["y"] = part.y;
    entry["w"] = box.w;
    entry["h"] = box.h;
    entry["rects"] = rects;
    entry["params"] = from_params(part.params);
    entry["label"] = to_godot(part.label);
    entry["housed"] = core::IsHoused(part.kind);
    godot::PackedInt32Array openings;
    for (const core::PortSpec& spec : core::Ports(part.kind)) {
      openings.append(static_cast<int32_t>(spec.port));
      openings.append(static_cast<int32_t>(core::GetPortSide(spec)));
    }
    entry["openings"] = openings;
    parts.append(entry);
  }
  godot::Array links;
  for (const core::Link& link : document.links) {
    godot::Dictionary entry;
    entry["id"] = link.id;
    entry["from"] = link.from.part;
    entry["from_port"] = static_cast<int>(link.from.port);
    entry["to"] = link.to.part;
    entry["to_port"] = static_cast<int>(link.to.port);
    links.append(entry);
  }
  godot::Array devices;
  for (const core::Device& device : document.devices) {
    godot::Array members;
    for (const core::EntityId member : device.members) {
      members.append(member);
    }
    godot::Dictionary entry;
    entry["id"] = device.id;
    entry["label"] = to_godot(device.label);
    entry["members"] = members;
    entry["function"] = static_cast<int>(device.function);
    devices.append(entry);
  }
  godot::Dictionary result;
  result["name"] = to_godot(document.name);
  result["board_width"] = document.board_width;
  result["board_height"] = document.board_height;
  result["ledge"] = core::LedgeLine(document);
  result["floor"] = core::FloorLine(document);
  result["parts"] = parts;
  result["links"] = links;
  result["devices"] = devices;
  return result;
}

}  // namespace pugo::native
