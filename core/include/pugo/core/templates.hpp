#ifndef PUGO_CORE_TEMPLATES_HPP
#define PUGO_CORE_TEMPLATES_HPP

// Released MVP-0 templates (PLAN §1 slices, CC §2.c recipes). Every template
// is built through the normal edit algebra, so it obeys exactly the rules a
// player's own Project does; nothing here is a special runtime.
//
// See also: docs/reference/core.md (Templates), core/tests/test_templates.cpp

#include <string_view>

#include "pugo/core/project.hpp"

namespace pugo::core {

enum class TemplateId : std::uint8_t {
  kBlank,
  kLittleClicker,  // button + counter + display: count every press
  kLittleJourney,  // a ramp from Pugo's mouth to a padded catcher
  kStarter,        // both Devices, the journey feeding the clicker's counter
};

[[nodiscard]] ProjectDocument MakeTemplate(TemplateId template_id,
                                           std::string_view name);

}  // namespace pugo::core

#endif  // PUGO_CORE_TEMPLATES_HPP
