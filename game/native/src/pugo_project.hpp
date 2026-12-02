#ifndef PUGO_NATIVE_PUGO_PROJECT_HPP
#define PUGO_NATIVE_PUGO_PROJECT_HPP

// PugoProject: the editor algebra (core::Editor) for GDScript. Edits are
// dictionaries; every result is a core Reason code (0 = accepted).
//
// See also: core/include/pugo/core/project.hpp,
// game/src/domain/project_model.gd

#include <cstdint>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include "pugo/core/project.hpp"

namespace pugo::native {

class PugoProject : public godot::RefCounted {
  GDCLASS(PugoProject, godot::RefCounted)

 public:
  void create_from_template(int64_t template_id, const godot::String& name);
  int64_t load_bytes(const godot::PackedByteArray& bytes);
  [[nodiscard]] godot::PackedByteArray to_bytes() const;

  godot::Dictionary apply_edit(const godot::Dictionary& edit);
  // Validates an edit against a copy without committing (ghost previews).
  [[nodiscard]] int64_t check_edit(const godot::Dictionary& edit) const;
  int64_t undo();
  int64_t redo();
  [[nodiscard]] bool can_undo() const;
  [[nodiscard]] bool can_redo() const;
  [[nodiscard]] int64_t revision() const;
  // RUN-ACTIVE-01: while set, construction edits return RunActive.
  void set_run_active(bool active);
  [[nodiscard]] bool is_run_active() const;

  [[nodiscard]] godot::Dictionary describe() const;
  [[nodiscard]] godot::String digest() const;
  // Footprint of a kind with given params, for palette previews and ghosts.
  [[nodiscard]] static godot::Dictionary footprint(
      int64_t kind, const godot::Dictionary& params);
  [[nodiscard]] static godot::Dictionary default_params(int64_t kind);

 protected:
  static void _bind_methods();

 private:
  core::Editor editor_{core::BlankProject("Untitled")};
};

}  // namespace pugo::native

#endif  // PUGO_NATIVE_PUGO_PROJECT_HPP
