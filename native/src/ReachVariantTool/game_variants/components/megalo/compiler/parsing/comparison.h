#pragma once
#include "./statement.h"

namespace Megalo::Script {
   class Comparison : public Statement {
      public:
         bool next_is_or = false;

      public:
         Comparison* clone() const noexcept; // doesn't clone (lhs) or (rhs)
         void negate() noexcept;
   };
}
