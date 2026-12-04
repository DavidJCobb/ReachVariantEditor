#pragma once
#include "./base.h"
namespace Megalo {
   namespace Script {
      class VariableReference;
   }
   class Opcode;
}

namespace Megalo::Script {
   class Statement : public ParsedItem {
      public:
         ~Statement();

      public:
         Opcode*            opcode = nullptr; // owned // a fully-compiled opcode; can be any condition or action, including "run nested trigger" for calls to user-defined functions
         VariableReference* lhs    = nullptr; // owned
         VariableReference* rhs    = nullptr; // owned
   };
}