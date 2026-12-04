#include "./user_defined_enum.h"
#include "../enums.h"

namespace Megalo::Script {
   UserDefinedEnum::~UserDefinedEnum() {
      if (this->definition) {
         delete this->definition;
         this->definition = nullptr;
      }
   }
   UserDefinedEnum::UserDefinedEnum(UserDefinedEnum&& other) {
      this->definition = other.definition;
      this->parent     = other.parent;
      other.definition = nullptr;
   }
   UserDefinedEnum& UserDefinedEnum::operator=(const UserDefinedEnum& other) noexcept {
      this->parent     = other.parent;
      if (other.definition) {
         this->definition = new Enum;
         *this->definition = *other.definition;
      } else {
         this->definition = nullptr;
      }
      return *this;
   }
   UserDefinedEnum& UserDefinedEnum::operator=(UserDefinedEnum&& other) noexcept {
      this->definition = other.definition;
      this->parent     = other.parent;
      other.definition = nullptr;
      return *this;
   }
}