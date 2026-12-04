#include "./comparison.h"
#include "../../conditions.h"
#include "../../opcode.h"
#include "../../opcode_arg_types/all_enums.h"
#include "../utils/get_comparison_opcode.h"

namespace {
   constexpr const bool else_inverts_operator_rather_than_using_not = true;
}

namespace Megalo::Script {
   Comparison* Comparison::clone() const noexcept {
      auto out = new Comparison;
      out->next_is_or = this->next_is_or;
      if (this->opcode)
         out->opcode = this->opcode->clone();
      return out;
   }
   void Comparison::negate() noexcept {
      this->next_is_or = !this->next_is_or;
      if (auto opcode = this->opcode) {
         auto cnd = dynamic_cast<Condition*>(opcode);
         if (cnd) {
            if constexpr (else_inverts_operator_rather_than_using_not) {
               if (cnd->function == &Utils::get_comparison_opcode()) {
                  auto arg = dynamic_cast<OpcodeArgValueCompareOperatorEnum*>(cnd->arguments[2]);
                  if (arg) {
                     arg->invert();
                     return;
                  }
               }
            }
            cnd->inverted = !cnd->inverted;
         }
      }
   }
}