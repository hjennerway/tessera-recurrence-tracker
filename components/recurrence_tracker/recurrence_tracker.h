#pragma once

#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/core/component.h"

namespace esphome::recurrence_tracker {

class RecurrenceTracker : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
};

}  // namespace esphome::recurrence_tracker
