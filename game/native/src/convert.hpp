#ifndef PUGO_NATIVE_CONVERT_HPP
#define PUGO_NATIVE_CONVERT_HPP

// Godot <-> core value conversions for the bridge. No rules here: invalid
// input becomes an ordinary core rejection, never a crash.
//
// See also: docs/reference/godot.md (Native bridge)

#include <cstdint>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <span>
#include <vector>

#include "pugo/core/project.hpp"

namespace pugo::native {

[[nodiscard]] std::vector<std::uint8_t> to_bytes(
    const godot::PackedByteArray& bytes);
[[nodiscard]] godot::PackedByteArray to_packed(
    std::span<const std::uint8_t> bytes);

// Builds an edit from {kind, target, part_kind, x, y, params{...}, from,
// from_port, to, to_port, label, members}; missing keys take their defaults.
[[nodiscard]] core::Edit to_edit(const godot::Dictionary& edit);
// The edit's kind and part kind name values the core knows (untrusted input).
[[nodiscard]] bool known_kinds(const godot::Dictionary& edit);
[[nodiscard]] core::PartParams to_params(const godot::Dictionary& params);
[[nodiscard]] godot::Dictionary from_params(const core::PartParams& params);

// A read-only description for presentation: board, parts with footprints,
// links and devices.
[[nodiscard]] godot::Dictionary describe(const core::ProjectDocument& document);

}  // namespace pugo::native

#endif  // PUGO_NATIVE_CONVERT_HPP
