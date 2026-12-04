#pragma once
#include <cstdint>

namespace Megalo::Script {
   enum class block_event : uint8_t {
      none,
      init,
      local_init,
      host_migration,
      double_host_migration,
      object_death,
      local,
      pregame,
      __error, // used when an event name is already taken, so we can catch when a duplicate "on" declaration hits EOF without a block after it. e.g. "on foo: do end   on foo:"
   };
}