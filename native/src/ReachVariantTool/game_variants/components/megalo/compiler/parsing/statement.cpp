#include "./statement.h"
#include "./variable_reference.h"
#include "../../opcode.h"

namespace Megalo::Script {
   Statement::~Statement() {
      if (this->lhs) {
         delete this->lhs;
         this->lhs = nullptr;
      }
      if (this->rhs) {
         delete this->rhs;
         this->rhs = nullptr;
      }
      if (this->opcode) {
         delete this->opcode;
         this->opcode = nullptr;
      }
   }
}