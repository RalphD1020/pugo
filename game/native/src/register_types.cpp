// GDExtension entry point: registers the bridge classes at scene level.
//
// See also: game/pugo_native.gdextension

#include <gdextension_interface.h>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include "pugo_ledger.hpp"
#include "pugo_lesson.hpp"
#include "pugo_project.hpp"
#include "pugo_session.hpp"

namespace {

void initialize(godot::ModuleInitializationLevel level) {
  if (level != godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
    return;
  }
  GDREGISTER_CLASS(pugo::native::PugoProject);
  GDREGISTER_CLASS(pugo::native::PugoSession);
  GDREGISTER_CLASS(pugo::native::PugoLesson);
  GDREGISTER_CLASS(pugo::native::PugoLedger);
}

void uninitialize(godot::ModuleInitializationLevel /*level*/) {}

}  // namespace

extern "C" {

GDExtensionBool GDE_EXPORT
pugo_library_init(GDExtensionInterfaceGetProcAddress get_proc_address,
                  GDExtensionClassLibraryPtr library,
                  GDExtensionInitialization* initialization) {
  const godot::GDExtensionBinding::InitObject init(get_proc_address, library,
                                                   initialization);
  init.register_initializer(initialize);
  init.register_terminator(uninitialize);
  init.set_minimum_library_initialization_level(
      godot::MODULE_INITIALIZATION_LEVEL_SCENE);
  return init.init();
}
}
