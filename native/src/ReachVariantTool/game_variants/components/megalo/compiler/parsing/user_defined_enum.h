#pragma once
namespace Megalo::Script {
   class Block;
   class Enum;
}

namespace Megalo::Script {
   class UserDefinedEnum {
      public:
         Enum*  definition = nullptr; // owned
         Block* parent     = nullptr; // unowned // used so we can tell when the enum goes out of scope
         //
         UserDefinedEnum(Enum* d, Block* p) : definition(d), parent(p) {}
         ~UserDefinedEnum();
         //
         UserDefinedEnum(UserDefinedEnum&&);
         UserDefinedEnum& operator=(const UserDefinedEnum&) noexcept;
         UserDefinedEnum& operator=(UserDefinedEnum&&) noexcept;
   };
}