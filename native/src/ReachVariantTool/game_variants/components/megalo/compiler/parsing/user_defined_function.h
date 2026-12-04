#pragma once
#include <cstdint>
#include <vector>
#include <QString>
#include "./block.h"
namespace Megalo::Script {
   class Alias;
}

namespace Megalo::Script {
   class UserDefinedFunction {
      //
      // This struct maps the name of a user-defined function to its index in the trigger list, and to its block. 
      // It is used to keep track of which user-defined functions are currently in-scope; the trigger index is 
      // used to compile calls to these functions, while the Block pointer is used so that we can detect when 
      // the function's containing block (i.e. this->block->parent) is closed (such that we can know when the 
      // function goes out of scope).
      //
      public:
         QString name;
         int32_t trigger_index = -1;
         Block*  content = nullptr;
         Block*  parent  = nullptr; // used so we can tell when the function goes out of scope

         std::vector<const Alias*> descendant_aliases; // used for allocation
            
         UserDefinedFunction() {}
         UserDefinedFunction(const QString& n, int32_t ti, Block& b) : name(n), trigger_index(ti), content(&b), parent(dynamic_cast<Block*>(b.parent)) {}
   };
}