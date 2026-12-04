#pragma once
#include <cstdint>
#include <vector>
#include "./base.h"
#include "../block_event.h"
namespace Megalo {
   namespace Script {
      class Comparison;
   }
   class OpcodeArgValueMegaloScope;
   class Trigger;
}

namespace Megalo::Script {
   class Block : public ParsedItem {
      public:
         enum class Type : uint8_t {
            basic, // do
            root,
            if_block,
            altif_block, // like elseif, but not mutually exclusive with its previous-sibling branch
            alt_block,   // like else,   but not mutually exclusive with its previous-sibling branch
            for_each_object,
            for_each_object_with_label,
            for_each_player,
            for_each_player_randomly,
            for_each_team,
            function
         };
         using Event = block_event;
         //
      public:
         OpcodeArgValueMegaloScope* inlined_trigger = nullptr;
         Trigger* trigger = nullptr;
         Trigger* tr_wrap = nullptr; // wrapper trigger; use to fix (on event: for ... do end) so that it compiles properly (since the game doesn't allow event types on loop triggers)
         QString  name; // only for functions
         bool     has_inline_specifier = false;
         QString  label_name;
         int32_t  label_index  = -1;
         size_t   caller_count = 0; // for functions
         Type     type  = Type::basic;
         Event    event = Event::none;
         std::vector<ParsedItem*> items;          // owned
         std::vector<Comparison*> conditions_alt; // owned // only used by alt(if)-blocks
         std::vector<Comparison*> conditions;     // owned // only used by if-blocks

         Block* get_nearest_function() {
            if (this->type == Type::function)
               return this;
            auto* bp = dynamic_cast<Block*>(this->parent);
            if (!bp)
               return nullptr;
            return bp->get_nearest_function();
         }
            
         ~Block();
         void insert_condition(Comparison*);
         void insert_item(ParsedItem*);
         ParsedItem* item(int32_t); // negative indices wrap around, i.e. -1 is the last element
         void remove_item(ParsedItem*);
         int32_t index_of_item(const ParsedItem*) const noexcept;
         //
         void get_ifs_for_alt(std::vector<Block*>& out) const;
         void make_alt_of(const Block& other);
         //
         void clear(bool deleting = false);
         void compile(Compiler&);
         //
         void for_each_function(std::function<void(Block*)>);
         //
         constexpr bool is_event_trigger() const noexcept { return this->event != Event::none; }
         constexpr bool is_inline_trigger() const noexcept {
            if (!this->has_inline_specifier)
               return false;
            if (this->event != Event::none)
               return false;
            if (this->parent == nullptr) {
               //
               // Top-level triggers cannot be inlined. An inlined trigger is an action; 
               // actions must exist somewhere inside of a non-inlined trigger (including 
               // inside of an inlined descendant trigger).
               //
               return false;
            }
            switch (this->type) {
               case Type::basic:
               case Type::if_block:
                  return true;
               case Type::altif_block:
               case Type::alt_block:
                  return true;
            }
            return false;
         }
            
      protected:
         void _get_effective_items(std::vector<ParsedItem*>& out, bool include_functions = true); // returns the list of items with only Statements and Blocks, i.e. only things that generate compiled output
         bool _is_if_block() const noexcept;
         void _make_trigger(Compiler&);
         void _setup_trigger_forge_label(Compiler&);
   };
}
