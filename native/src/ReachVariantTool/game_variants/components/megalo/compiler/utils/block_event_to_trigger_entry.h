#pragma once
#include "../block_event.h"
#include "../../trigger.h"

namespace Megalo::Script::Utils {
   constexpr entry_type block_event_to_trigger_entry(block_event type) {
      switch (type) {
         case block_event::double_host_migration:
         case block_event::host_migration:
            return entry_type::on_host_migration;
         case block_event::init:
            return entry_type::on_init;
         case block_event::local:
            return entry_type::local;
         case block_event::local_init:
            return entry_type::on_local_init;
         case block_event::object_death:
            return entry_type::on_object_death;
         case block_event::pregame:
            return entry_type::pregame;
      }
      return entry_type::normal;
   }
}