#include "pugo_project.hpp"

#include <cstddef>
#include <cstdint>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <string>

#include "convert.hpp"
#include "pugo/core/catalog.hpp"
#include "pugo/core/project.hpp"
#include "pugo/core/sha256.hpp"
#include "pugo/core/templates.hpp"

namespace pugo::native {

void PugoProject::create_from_template(int64_t template_id,
                                       const godot::String& name) {
  const godot::CharString utf8 = name.utf8();
  const std::string label(utf8.get_data(),
                          static_cast<std::size_t>(utf8.length()));
  const auto clamped = static_cast<core::TemplateId>(
      template_id > static_cast<int64_t>(core::TemplateId::kStarter) ||
              template_id < 0
          ? 0
          : template_id);
  editor_ = core::Editor(core::MakeTemplate(clamped, label));
}

int64_t PugoProject::load_bytes(const godot::PackedByteArray& bytes) {
  const core::DecodeResult decoded = core::Decode(native::to_bytes(bytes));
  if (decoded.reason == core::Reason::kOk) {
    editor_ = core::Editor(decoded.document);
  }
  return static_cast<int64_t>(decoded.reason);
}

godot::PackedByteArray PugoProject::to_bytes() const {
  return to_packed(core::Encode(editor_.Document()));
}

godot::Dictionary PugoProject::apply_edit(const godot::Dictionary& edit) {
  if (!known_kinds(edit)) {
    godot::Dictionary rejected;
    rejected["reason"] = static_cast<int64_t>(core::Reason::kMalformed);
    rejected["created"] = 0;
    return rejected;
  }
  const core::EditResult result = editor_.Apply(to_edit(edit));
  godot::Dictionary out;
  out["reason"] = static_cast<int64_t>(result.reason);
  out["created"] = result.created;
  return out;
}

int64_t PugoProject::check_edit(const godot::Dictionary& edit) const {
  if (editor_.RunActive()) {
    return static_cast<int64_t>(core::Reason::kRunActive);
  }
  if (!known_kinds(edit)) {
    return static_cast<int64_t>(core::Reason::kMalformed);
  }
  core::ProjectDocument copy = editor_.Document();
  return static_cast<int64_t>(core::ApplyEdit(copy, to_edit(edit)).reason);
}

int64_t PugoProject::undo() { return static_cast<int64_t>(editor_.Undo()); }

int64_t PugoProject::redo() { return static_cast<int64_t>(editor_.Redo()); }

bool PugoProject::can_undo() const { return editor_.CanUndo(); }

bool PugoProject::can_redo() const { return editor_.CanRedo(); }

int64_t PugoProject::revision() const {
  return static_cast<int64_t>(editor_.Revision());
}

void PugoProject::set_run_active(bool active) { editor_.SetRunActive(active); }

bool PugoProject::is_run_active() const { return editor_.RunActive(); }

godot::Dictionary PugoProject::describe() const {
  return native::describe(editor_.Document());
}

godot::String PugoProject::digest() const {
  const std::string hex = core::ToHex(core::Digest(editor_.Document()));
  return {hex.c_str()};
}

godot::Dictionary PugoProject::footprint(int64_t kind,
                                         const godot::Dictionary& params) {
  const auto part_kind = static_cast<core::PartKind>(kind);
  godot::Dictionary out;
  if (!core::IsKnownKind(static_cast<std::uint8_t>(kind))) {
    return out;
  }
  const core::PartParams resolved = to_params(params);
  const core::Rect box = core::Bounds(part_kind, resolved);
  godot::PackedInt32Array rects;
  for (const core::Rect& rect : core::Footprint(part_kind, resolved)) {
    rects.append(rect.x);
    rects.append(rect.y);
    rects.append(rect.w);
    rects.append(rect.h);
  }
  out["w"] = box.w;
  out["h"] = box.h;
  out["rects"] = rects;
  return out;
}

godot::Dictionary PugoProject::default_params(int64_t kind) {
  return from_params(core::DefaultParams(static_cast<core::PartKind>(kind)));
}

void PugoProject::_bind_methods() {
  using godot::ClassDB;
  using godot::D_METHOD;
  ClassDB::bind_method(D_METHOD("create_from_template", "template_id", "name"),
                       &PugoProject::create_from_template);
  ClassDB::bind_method(D_METHOD("load_bytes", "bytes"),
                       &PugoProject::load_bytes);
  ClassDB::bind_method(D_METHOD("to_bytes"), &PugoProject::to_bytes);
  ClassDB::bind_method(D_METHOD("apply_edit", "edit"),
                       &PugoProject::apply_edit);
  ClassDB::bind_method(D_METHOD("check_edit", "edit"),
                       &PugoProject::check_edit);
  ClassDB::bind_method(D_METHOD("undo"), &PugoProject::undo);
  ClassDB::bind_method(D_METHOD("redo"), &PugoProject::redo);
  ClassDB::bind_method(D_METHOD("can_undo"), &PugoProject::can_undo);
  ClassDB::bind_method(D_METHOD("can_redo"), &PugoProject::can_redo);
  ClassDB::bind_method(D_METHOD("revision"), &PugoProject::revision);
  ClassDB::bind_method(D_METHOD("set_run_active", "active"),
                       &PugoProject::set_run_active);
  ClassDB::bind_method(D_METHOD("is_run_active"), &PugoProject::is_run_active);
  ClassDB::bind_method(D_METHOD("describe"), &PugoProject::describe);
  ClassDB::bind_method(D_METHOD("digest"), &PugoProject::digest);
  ClassDB::bind_static_method("PugoProject",
                              D_METHOD("footprint", "kind", "params"),
                              &PugoProject::footprint);
  ClassDB::bind_static_method("PugoProject", D_METHOD("default_params", "kind"),
                              &PugoProject::default_params);
}

}  // namespace pugo::native
