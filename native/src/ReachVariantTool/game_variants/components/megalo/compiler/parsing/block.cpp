#include "./block.h"
#include "./alias.h"
#include "./comparison.h"
#include "../compiler.h"
#include "../../opcode_arg_types/all_indices.h"
#include "../../opcode_arg_types/megalo_scope.h"
#include "../utils/block_event_to_trigger_entry.h"
#include "services/ini.h"

namespace Megalo::Script {
   namespace {
      block_type _block_type_to_trigger_type(Block::Type type) {
         using namespace Megalo;
         using namespace Megalo::Script;
         switch (type) {
            case Block::Type::basic:
            case Block::Type::if_block:
            case Block::Type::altif_block:
            case Block::Type::alt_block:
               break;
            case Block::Type::for_each_object:
               return block_type::for_each_object;
               break;
            case Block::Type::for_each_object_with_label:
               return block_type::for_each_object_with_label;
               break;
            case Block::Type::for_each_player:
               return block_type::for_each_player;
               break;
            case Block::Type::for_each_player_randomly:
               return block_type::for_each_player_randomly;
               break;
            case Block::Type::for_each_team:
               return block_type::for_each_team;
               break;
         }
         return block_type::normal;
      }
   }

   Block::~Block() {
      this->clear(true);
   }
   void Block::insert_condition(Comparison* item) {
      this->conditions.push_back(item);
      item->owner = this;
   }
   void Block::insert_item(ParsedItem* item) {
      this->items.push_back(item);
      item->parent = this;
   }
   ParsedItem* Block::item(int32_t i) {
      if (i < 0) {
         i = this->items.size() + i;
         if (i < 0)
            return nullptr;
      } else if (i >= this->items.size())
         return nullptr;
      return this->items[i];
   }
   void Block::remove_item(ParsedItem* item) {
      int i;
      int size = this->items.size();
      for (i = size - 1; i >= 0; --i) {
         if (this->items[i] == item) {
            this->items.erase(this->items.begin() + i);
            item->parent = nullptr;
            return;
         }
      }
   }
   int32_t Block::index_of_item(const ParsedItem* target) const noexcept {
      auto size = this->items.size();
      for (size_t i = 0; i < size; ++i)
         if (this->items[i] == target)
            return i;
      return -1;
   }
   void Block::get_ifs_for_alt(std::vector<Block*>& out) const {
      out.clear();
      auto* parent = dynamic_cast<Block*>(this->parent);
      if (!parent)
         return;
      auto i = parent->index_of_item(this);
      static_assert(std::is_signed_v<decltype(i)>);
      if (--i < 0)
         return;
      for (; i >= 0; i--) {
         auto* sibling = parent->items[i];
         auto* block   = dynamic_cast<Block*>(sibling);
         if (!block)
            break;
         switch (block->type) {
            case Type::if_block:
            case Type::altif_block:
            case Type::alt_block:
               out.push_back(block);
         }
         if (block->type != Type::altif_block)
            break;
      }
      std::reverse(out.begin(), out.end());
   }
   void Block::make_alt_of(const Block& other) {
      size_t size_e = other.conditions_alt.size();
      size_t size_c = other.conditions.size();
      /*//
      //
      // Don't do this. Given a new `alt` or `altif` block, we call this function 
      // once per preceding `alt`, `altif`, or `if` block (up to and not past the 
      // first seen `if` block). If we copy the conditions-alt from the former 
      // two block types, then we end up duplicating the negated conditions as 
      // you add more branches, i.e.
      //
      //    if a then
      //    altif b then
      //    altif c then
      //    end
      //
      // compiles as
      //
      //    if a then
      //    end
      //    if not a and b then
      //    end
      //    if not a and not a and not b and c then
      //    end
      //    if not a and not a and not b and not a and not b and not c then
      //    end
      //
      // which is obviously wrong.
      //
      this->conditions_alt.reserve(this->conditions_alt.size() + size_e + size_c);
      for (size_t i = 0; i < size_e; ++i) {
         auto cnd   = other.conditions_alt[i];
         auto clone = cnd->clone();
         this->conditions_alt.push_back(clone);
         if (i == size_e - 1)
            clone->next_is_or = false;
      }
      //*/
      for (size_t i = 0; i < size_c; ++i) {
         auto cnd   = other.conditions[i];
         auto clone = cnd->clone();
         clone->negate();
         this->conditions_alt.push_back(clone);
         if (i == size_c - 1)
            clone->next_is_or = false;
      }
   }
   
   void Block::clear(bool deleting) {
      //
      // We don't want to delete aliases unless we're deleting the entire Block, or we'll get 
      // memory access errors.
      //
      if (deleting) {
         for (auto* item : this->items)
            delete item;
         this->items.clear();
      } else {
         std::vector<ParsedItem*> keep;
         //
         for (auto* item : this->items) {
            if (auto alias = dynamic_cast<Alias*>(item)) {
               keep.push_back(alias);
               continue;
            }
            delete item;
         }
         this->items.clear();
         std::swap(this->items, keep);
      }
      //
      for (auto* condition : this->conditions_alt)
         delete condition;
      this->conditions_alt.clear();
      for (auto* condition : this->conditions)
         delete condition;
      this->conditions.clear();
   }
   
   void Block::_get_effective_items(std::vector<ParsedItem*>& out, bool include_functions) {
      out.clear();
      for (auto item : this->items) {
         if (auto block = dynamic_cast<Block*>(item)) {
            if (!include_functions) {
               if (block->type == Type::function)
                  continue;
            }
            out.push_back(item);
            continue;
         }
         if (dynamic_cast<Statement*>(item)) {
            out.push_back(item);
            continue;
         }
      }
   }
   bool Block::_is_if_block() const noexcept {
      switch (this->type) {
         case Type::if_block:
         case Type::altif_block:
         case Type::alt_block:
            return true;
      }
      return false;
   }
   void Block::_setup_trigger_forge_label(Compiler& compiler) {
      //
      // TODO: MAKE THIS AND OpcodeArgValueForgeLabel::compile SHARE SOME HELPER FUNCTION, IDEALLY 
      // ON Compiler.
      //
      auto t = this->trigger;
      //
      if (this->label_name.isEmpty()) {
         auto  index = this->label_index;
         auto& list  = compiler.get_variant().scriptContent.forgeLabels;
         if (index < 0 || index >= list.size()) {
            compiler.raise_error(QString("Label index %1 does not exist.").arg(index));
         } else {
            t->forgeLabel = &list[index];
         }
      } else {
         int32_t index = -1;
         auto&   list  = compiler.get_variant().scriptContent.forgeLabels;
         for (size_t i = 0; i < list.size(); ++i) {
            auto& label = list[i];
            ReachString* name = label.name;
            if (!name)
               continue;
            QString english = QString::fromUtf8(name->get_content(reach::language::english).c_str());
            if (english == this->label_name) {
               if (index != -1) {
                  QString lit = cobb::string_scanner::escape(this->label_name, '"');
                  compiler.raise_error(QString("The specified string literal (\"%1\") matches multiple defined Forge labels. Use an index instead.").arg(lit));
               }
               index = i;
            }
         }
         if (index == -1) {
            compiler._trigger_needs_forge_label(*t, this->label_name);
         } else
            t->forgeLabel = &list[index];
      }
   }
   void Block::_make_trigger(Compiler& compiler) {
      if (this->type == Type::function) {
         assert(this->trigger && "The Compiler should've given this user-defined-function Block a trigger when it was first opened.");
         this->trigger->blockType = block_type::normal;
         this->trigger->entryType = entry_type::subroutine;
         if (this->event != Event::none)
            this->trigger->entryType = Utils::block_event_to_trigger_entry(this->event);
         //
         std::vector<ParsedItem*> items;
         this->_get_effective_items(items, false);
         if (items.size() == 1) {
            //
            // If the function only contains a single block, then use that block's type. For example, the following 
            // function should compile as a single for-loop trigger:
            //
            //    function example()    -- this Block owns   the Trigger
            //       for each player do -- this Block shares the Trigger
            //          action
            //       end
            //    end
            //
            auto item = dynamic_cast<Block*>(this->items[0]);
            if (item) {
               //
               // TODO: Currently, we do not allow nested blocks to be event handlers. However, I want 
               // to be future-compatible and make sure that most parts of our code handle that sensibly 
               // anyway, in part because the file format would allow for it and I'm not 100% sure that 
               // the runtime wouldn't. Accordingly, we should make the following changes: we should 
               // bail out of this branch without making the nested block share a trigger with the 
               // containing function block, IF both blocks have an event type and these types differ 
               // from each other.
               // 
               // TODO: If we allow event handlers within nested blocks, we need to ensure that a for-loop 
               // can't be an event handler. The game considers that an invalid file.
               //
               item->trigger = this->trigger; // get the inner Block to write into the function's trigger
               this->trigger->blockType = _block_type_to_trigger_type(item->type);
               if (item->type == Block::Type::for_each_object_with_label) {
                  this->label_name  = item->label_name;
                  this->label_index = item->label_index;
                  this->_setup_trigger_forge_label(compiler);
               }
            }
         }
         return;
      }
      if (this->trigger)
         //
         // If we already have a trigger, then we're meant to compile our content directly into that 
         // trigger. This will generally be the case for things like the last if-block inside of a 
         // trigger:
         //
         //    for each player do
         //       action
         //       if condition then -- not the last thing in the block, so needs its own Trigger
         //          action
         //       end
         //       if condition then -- the last thing in the block, so writes into parent block's Trigger
         //          action
         //       end
         //    end
         //
         return;
      //
      auto   t = this->trigger = new Trigger;
      size_t ti = compiler.results.triggers.size(); // index of this trigger in the full trigger list
      compiler.results.triggers.push_back(t);
      if (this->parent) {
         t->entryType = entry_type::normal;
         //
         auto block = dynamic_cast<const Block*>(this->parent);
         if (block && block->type != Type::root)
            t->entryType = entry_type::subroutine;
      }
      //
      if (this->event != Event::none) {
         t->entryType = Utils::block_event_to_trigger_entry(this->event);
         //
         if (this->event == Event::double_host_migration) // double host migration uses the same entry_type as host migration, so we need to special-case it
            compiler.results.events.indices.doubleHostMigrate = ti;
         else
            compiler.results.events.set_index_of_event(t->entryType, ti);
      }
      switch (this->type) {
         case Type::basic:
         case Type::if_block:
         case Type::altif_block:
         case Type::alt_block:
            break;
         case Type::for_each_object:
            t->blockType = block_type::for_each_object;
            break;
         case Type::for_each_object_with_label:
            t->blockType = block_type::for_each_object_with_label;
            this->_setup_trigger_forge_label(compiler);
            break;
         case Type::for_each_player:
            t->blockType = block_type::for_each_player;
            break;
         case Type::for_each_player_randomly:
            t->blockType = block_type::for_each_player_randomly;
            break;
         case Type::for_each_team:
            t->blockType = block_type::for_each_team;
            break;
      }
      if (this->event != Event::none) {
         //
         // "on:for workaround:"
         //
         // The game engine considers files invalid if they contain constructions like:
         // 
         //    on event name: for anything do
         //    end
         // 
         // The solution is to create a wrapper trigger:
         // 
         //    on event name: do
         //       for anything do
         //       end
         //    end
         // 
         // The code to compile blocks will need to check for a wrapper trigger for 
         // inner blocks when compiling their containing outer blocks.
         //
         switch (this->type) {
            case Type::for_each_object:
            case Type::for_each_object_with_label:
            case Type::for_each_player:
            case Type::for_each_player_randomly:
            case Type::for_each_team:
               this->tr_wrap = new Trigger;
               {
                  size_t wi = compiler.results.triggers.size(); // index of this trigger in the full trigger list
                  compiler.results.triggers.push_back(this->tr_wrap);
                  //
                  auto et = t->entryType;
                  this->tr_wrap->entryType = et;
                  t->entryType = entry_type::subroutine;
                  if (this->event == Event::double_host_migration) // double host migration uses the same entry_type as host migration, so we need to special-case it
                     compiler.results.events.indices.doubleHostMigrate = wi;
                  else
                     compiler.results.events.set_index_of_event(et, wi);
                  //
                  // Have the wrapper call the inner trigger:
                  //
                  auto call = new Action;
                  this->tr_wrap->opcodes.push_back(call);
                  call->function = &actionFunction_runNestedTrigger;
                  auto arg = (call->function->arguments[0].typeinfo.factory)();
                  call->arguments.push_back(arg);
                  auto arg_c = dynamic_cast<OpcodeArgValueTrigger*>(arg);
                  assert(arg_c && "The argument to the ''run nested trigger'' opcode isn't OpcodeArgValueTrigger anymore? Did someone change the opcode-base?");
                  arg_c->value = ti;
               }
               break;
         }


         // tr_wrap
      }
   }
   void Block::compile(Compiler& compiler) {
      std::vector<ParsedItem*> items;
      this->_get_effective_items(items);
      size_t size = items.size();
      if (!size) {
         //
         // Don't compile the contents of an empty block. (This can happen both when the script author 
         // writes an empty block, and when we run this function on the root to compile any loose 
         // statements just before the start of a top-level block.)
         //
         return;
      }
      //
      CodeBlock* body      = nullptr;
      bool       is_inline = this->is_inline_trigger();
      if (!is_inline) {
         this->_make_trigger(compiler);
         assert(this->trigger != nullptr);
         body = this->trigger;
      } else {
         this->inlined_trigger = new OpcodeArgValueMegaloScope;
         body = &this->inlined_trigger->data;
      }
      {  // Conditions on "if" blocks

         bool is_top_level = dynamic_cast<Script::Block*>(this->parent) == nullptr;
         //
         // Technically, we've already compiled our conditions, but we haven't placed them 
         // into a compiled trigger. We'll be doing that here.
         //
         // For top-level conditions, we need to retain the opcodes we compile so that 
         // top-level alt(if) branches can see and invert them. However, Statement::opcode 
         // is an owning pointer: if we retain the opcodes, we'll also delete them when we 
         // get destroyed. To prevent that from breaking our compiled triggers, we'll have 
         // to clone the condition opcodes.
         //

         //
         // Re: `count`:
         // 
         // Multiple Blocks can share one Trigger, and the or-groups need to be unique across 
         // the entire Trigger. Therefore, to properly track the current or-group, we need to 
         // stash it somewhere on the Trigger.
         // 
         // We'll co-opt the `conditionCount` field, since that'll be overwritten later when 
         // the file is saved.
         //
         auto& count = body->raw.conditionCount;

         for (auto item : this->conditions_alt) {
            auto cnd = dynamic_cast<Condition*>(item->opcode);
            if (cnd) {
               cnd->or_group = count;
               if (is_top_level) {
                  body->opcodes.push_back(cnd->clone());
               } else {
                  body->opcodes.push_back(cnd);
                  item->opcode = nullptr;
               }
            }
            if (!item->next_is_or)
               count += 1;
         }
         for (auto item : this->conditions) {
            auto cnd = dynamic_cast<Condition*>(item->opcode);
            if (cnd) {
               cnd->or_group = count;
               if (is_top_level) {
                  body->opcodes.push_back(cnd->clone());
               } else {
                  body->opcodes.push_back(cnd);
                  item->opcode = nullptr;
               }
            }
            if (!item->next_is_or)
               count += 1;
         }
      }
      for (size_t i = 0; i < size; i++) {
         bool is_last = (i == size - 1);
         auto item    = items[i];
         auto block   = dynamic_cast<Block*>(item);
         if (block) {
            auto child_is_inline = block->is_inline_trigger();
            if (!child_is_inline) {
               if (block->_is_if_block() && !block->is_event_trigger()) {
                  if (is_last)
                     block->trigger = this->trigger;
                  else {

                     if (ReachINI::Compiler::bInlineIfs.current.b) {
                        child_is_inline = block->has_inline_specifier = true;
                     }

                  }
               }
            }

            block->compile(compiler);

            if (child_is_inline) {
               if (!block->inlined_trigger) {
                  //
                  // This can happen if the inlined block was empty.
                  //
                  continue;
               }
               auto* call = new Action;
               body->opcodes.push_back(call);
               call->function = &actionFunction_runInlineTrigger;
               call->arguments.push_back(block->inlined_trigger);
               continue;
            }
            assert(!block->inlined_trigger);

            if (!block->trigger)  // empty blocks get skipped
               continue;

            if (block->type == Block::Type::function) {
               //
               // We don't want to mis-compile function definitions as function calls. Additionally, we should 
               // emit compile-time warnings or notices based on function usage.
               //
               if (block->caller_count < 2) {
                  Compiler::pos start;
                  start.line   = block->line;
                  start.offset = block->range.start;
                  start.last_newline = block->range.start - block->col;
                  if (block->caller_count == 0) {
                     compiler.raise_notice(
                        start,
                        QString("User-defined function \"%1\" isn't called from anywhere. Is this intentional?")
                           .arg(block->name)
                     );
                  } else if (block->caller_count == 1) {
                     compiler.raise_notice(
                        start,
                        QString("User-defined function \"%1\" is only called from one place. When decompiling this gametype, it will not appear as a function; a function that is called from only one place is indistinguishable from a nested block.")
                           .arg(block->name)
                     );
                  }
               }
               //
               // Don't compile a call:
               //
               continue;
            }

            auto* block_trigger = block->tr_wrap ? block->tr_wrap : block->trigger; // needed for the on:for workaround
            if (block_trigger != this->trigger) {
               //
               // Create a "call nested trigger" opcode.
               //
               auto call = new Action;
               body->opcodes.push_back(call);
               call->function = &actionFunction_runNestedTrigger;
               auto arg = (call->function->arguments[0].typeinfo.factory)();
               call->arguments.push_back(arg);
               auto arg_c = dynamic_cast<OpcodeArgValueTrigger*>(arg);
               assert(arg_c && "The argument to the ''run nested trigger'' opcode isn't OpcodeArgValueTrigger anymore? Did someone change the opcode-base?");
               arg_c->value = compiler._index_of_trigger(*block_trigger);
               assert(arg_c->value >= 0 && "Nested block trigger isn't in the Compiler's trigger list?!");
            }
            continue;
         }
         auto statement = dynamic_cast<Statement*>(item);
         if (statement) {
            if (auto opcode = statement->opcode) {
               body->opcodes.push_back(opcode);
               statement->opcode = nullptr;
            }
            continue;
         }
      }
   }

   void Block::for_each_function(std::function<void(Block*)> functor) {
      if (this->type == Type::function)
         (functor)(this);
      for (auto* child : this->items)
         if (auto* nested = dynamic_cast<Block*>(child))
            nested->for_each_function(functor);
   }
}