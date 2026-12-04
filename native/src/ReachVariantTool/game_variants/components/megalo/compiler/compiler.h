#pragma once
#include <functional>
#include <optional>
#include <vector>
#include <QMultiMap>
#include <QString>
#include "../../../../helpers/string_scanner.h"
#include "../opcode_arg_type_registry.h"
#include "../trigger.h"
#include "../variable_declarations.h"
#include "parsing/base.h"
#include "parsing/alias.h"
#include "parsing/block.h"
#include "parsing/comparison.h"
#include "parsing/statement.h"
#include "parsing/user_defined_enum.h"
#include "parsing/user_defined_function.h"
#include "parsing/variable_reference.h"
#include "../../../types/multiplayer.h"
#include "variable_usage_set.h"

namespace Megalo {
   class OpcodeArgValueMegaloScope;
   class Compiler;
   //
   namespace Script {
      class Enum;
      class Namespace;
   }
   //
   class Compiler : public cobb::string_scanner {
      public:
         struct LogEntry {
            QString text;
            pos     pos;
            //
            LogEntry() {}
            LogEntry(const QString& t, cobb::string_scanner::pos p) : text(t), pos(p) {}
         };
         using log_t = std::vector<LogEntry>;
         struct log_checkpoint {
            size_t notices      = 0;
            size_t warnings     = 0;
            size_t errors       = 0;
            size_t fatal_errors = 0;
         };
         
         enum class unresolved_string_pending_action {
            create,
            use_existing,
         };
         class unresolved_str {
            friend Compiler;
            //
            // Some function arguments take a string. We want script authors to be able to specify strings as 
            // string literals, as integer literals (referring to indices in the string table), or as aliases 
            // of integer literals. However, what do we do if the script author specifies a non-existent 
            // string? If they used a bad index, then we should just fail compiling with an error. However, 
            // if they used a string literal that doesn't match any English-language strings in the variant, 
            // or if they used a string literal that matches multiple identical English-language strings in 
            // the variant, then we should treat it as an "unresolved string reference."
            //
            // Unresolved string references will be remembered throughout the compile process. When the script 
            // is fully compiled, the UI will allow the script author to choose how to handle these -- whether 
            // we should create the new string in the string table, or use an existing string. (The author can 
            // also just abort compiling.) Once the user has chosen an action, we can properly compile the 
            // affected OpcodeArgValue by stringifying the index of the chosen string, and repeating the 
            // original OpcodeArgValue::compile call with that string as the "argument text."
            //
            // Crucially, (unresolved_str) does not own its pointer to the OpcodeArgValue. This means that we 
            // can only add unresolved string references to the compiler's list when we're sure that their 
            // containing Opcodes will be retained (i.e. no fatal errors or anything else that would lead to 
            // the opcode being discarded). In practice, string values only make sense as function call args, 
            // so we only need to handle this there: we create a temporary (unresolved_str_list) to hold any 
            // unresolved string references encountered when parsing a function call's arguments, and when 
            // we're sure that we're going to retain the Opcode for that function call, we commit this temp-
            // orary list to the compiler's main list. (Conveniently, this also allows us to make this system 
            // work with the way we resolve function overloads.)
            //
            protected:
               OpcodeArgValue* value = nullptr;
               uint8_t part = 0;
               bool    handled = false;
               //
            public:
               using action = unresolved_string_pending_action;
               //
               struct {
                  unresolved_string_pending_action action = unresolved_string_pending_action::create;
                  uint8_t index = 0;
               } pending;
               //
               unresolved_str(OpcodeArgValue& v, uint8_t p) : value(&v), part(p) {}
         };
         using unresolved_str_list = QMultiMap<QString, unresolved_str>;
         
      protected:
         using keyword_handler_t = void (Compiler::*)(const pos);
         
      protected:
         enum class c_joiner {
            none,
            c_and,
            c_or,
         };

         struct UnresolvedTriggerForgeLabel {
            Trigger* trigger = nullptr;
            QString  label_name;
         };

         struct UnresolvedOpcodeForgeLabel {
            struct argument {
               size_t  argument_index;
               QString label_name;
            };

            Opcode* opcode = nullptr;
            std::vector<argument> labels;
         };
         
         Script::Block* root  = nullptr; // Compiler has ownership of all Blocks, Statements, etc., and will delete them when it is destroyed.
         Script::Block* block = nullptr; // current block being parsed
         Script::Block::Event next_event = Script::Block::Event::none;
         bool     inline_next_block     = false;
         bool     negate_next_condition = false;
         c_joiner next_condition_joiner = c_joiner::none;
         std::vector<Script::Alias*> aliases_in_scope; // unowned pointers; the aliases are owned by their containing Blocks
         std::vector<Script::UserDefinedEnum> enums_in_scope;
         std::vector<Script::UserDefinedFunction> functions_in_scope;
         std::vector<Script::Block*> already_compiled_blocks;
         GameVariantDataMultiplayer& variant;
         //
         log_t notices;
         log_t warnings;
         log_t errors;
         log_t fatal_errors;
         //
         std::vector<UnresolvedTriggerForgeLabel> triggers_pending_forge_labels;
         std::vector<UnresolvedOpcodeForgeLabel>  opcodes_pending_forge_labels;
         
         void _commit_unresolved_strings(unresolved_str_list&);
         
      public:
         struct {
            bool success = false;
            std::vector<Trigger*> triggers; // owned by the Compiler UNLESS (results.success) is true
            TriggerEntryPoints    events;
            unresolved_str_list   unresolved_strings;
            struct {
               VariableDeclarationSet global = VariableDeclarationSet(Megalo::variable_scope::global);
               VariableDeclarationSet player = VariableDeclarationSet(Megalo::variable_scope::player);
               VariableDeclarationSet object = VariableDeclarationSet(Megalo::variable_scope::object);
               VariableDeclarationSet team   = VariableDeclarationSet(Megalo::variable_scope::team);
            } variables;
         } results;
         //
         Compiler(GameVariantDataMultiplayer& mp) : string_scanner(""), variant(mp) {}
         ~Compiler();
         //
         inline const GameVariantDataMultiplayer& get_variant() const noexcept { return this->variant; }
         //
         void raise_error(const QString& text);
         void raise_error(const pos& pos, const QString& text);
         void raise_fatal(const QString& text);
         void raise_fatal(const pos& pos, const QString& text);
         void raise_warning(const QString& text);
         void raise_warning(const pos& pos, const QString& text);
         void raise_notice(const QString& text);
         void raise_notice(const pos& pos, const QString& text);
         void validate_format_string_tokens(const QString&);
         //
         void parse(QString text); // parse and compile the text
         void apply(); // applies compiled content to the game variant, and relinquishes ownership of it
         bool handle_unresolved_string_references(); // handles any strings with an action set; returns success bool (failure if any unresolved remain)
         inline unresolved_str_list& get_unresolved_string_references() noexcept { return this->results.unresolved_strings; }
         //
         QVector<QString> get_new_forge_label_names() const;
         bool new_forge_label_not_yet_tracked(const QString& name) const;
         
         inline bool has_errors() const noexcept { return !this->errors.empty() || !this->fatal_errors.empty(); }
         inline bool has_fatal() const noexcept { return !this->fatal_errors.empty(); }
         inline const log_t& get_notices() const noexcept { return this->notices; }
         inline const log_t& get_warnings() const noexcept { return this->warnings; }
         inline const log_t& get_non_fatal_errors() const noexcept { return this->errors; }
         inline const log_t& get_fatal_errors() const noexcept { return this->fatal_errors; }
         
         [[nodiscard]] static bool is_keyword(QString word);
         [[nodiscard]] bool try_decode_enum_reference(QString word, int32_t& out) const;
         [[nodiscard]] bool try_get_integer(string_scanner&, int32_t& out) const;
         [[nodiscard]] arg_compile_result try_get_integer_or_word(
            string_scanner&,
            int32_t& out_int,
            QString& out_name,
            QString thing_getting,
            OpcodeArgTypeinfo* word_must_be_imported_from = nullptr,
            int32_t limit_int = -1,
            OpcodeArgTypeinfo* prefer_imported_names_when_leading_integers = nullptr // HACK for incident names that begin with numbers
         ) const;
         //
         [[nodiscard]] Script::Alias* lookup_relative_alias(QString name, const OpcodeArgTypeinfo* relative_to) const;
         [[nodiscard]] Script::Alias* lookup_absolute_alias(QString name) const;
         [[nodiscard]] Script::UserDefinedEnum* lookup_user_defined_enum(QString name) const;
         [[nodiscard]] Script::UserDefinedFunction* lookup_user_defined_function(QString name) const;
         
         log_checkpoint create_log_checkpoint();
         void revert_to_log_checkpoint(log_checkpoint);
         bool checkpoint_has_errors(log_checkpoint) const noexcept;
         
         Script::VariableReference* arg_to_variable(QString) noexcept; // caller is responsible for freeing the returned variable
         Script::VariableReference* arg_to_variable(string_scanner& arg) noexcept; // caller is responsible for freeing the returned variable // runs (arg.extract_word)
         void imply_variable(variable_scope, variable_type, uint8_t index) noexcept; // for OpcodeArgValueObjectPlayerVariable
         
         enum class name_source {
            none,
            action,
            condition,
            imported_name,
            namespace_name,
            namespace_member,
            static_typename,
            variable_typename,
         };
         [[nodiscard]] static name_source check_name_is_taken(const QString& name, OpcodeArgTypeRegistry::type_list_t& name_is_imported_from);
         
         int32_t _index_of_trigger(const Trigger&) const noexcept; // is public for Block
         void _trigger_needs_forge_label(Trigger&, QString name); // is public for Block
         
      protected:
         VariableDeclarationSet* _get_variable_declaration_set(variable_scope) noexcept;
         
         struct statement_side {
            statement_side() = delete;
            enum type : int {
               none,
               integer,
               string,
               word,
            };
         };
         using statement_side_t = statement_side::type;
         statement_side_t _extract_statement_side(QString& out_str, int32_t& out_int);
         //
         static keyword_handler_t __get_handler_for_keyword(QString) noexcept;

         Action* __compile_assignment_intrinsic(Script::VariableReference& lhs, Script::VariableReference& rhs, const QString& op, bool checked = true);
         
         Script::VariableReference* __parseActionRHS(QString& op, const pos& prior, Script::VariableReference* lhs, bool allow_abs_hack);
         void _parseAction();
         bool _parseCondition(); // return value = stop looking for more conditions
         bool __parseConditionEnding();
         //
         void _parseBlockConditions();
         //
         void _applyConditionModifiers(Script::Comparison*); // applies "not", "and", "or", and then resets the relevant state on the Compiler
         Script::VariableReference* __parseVariable(QString, bool is_alias_definition = false, bool is_write_access = false); // adds the variable to the appropriate VariableDeclarationSet as appropriate
         //
         void __parseFunctionArgs(const OpcodeBase&, Opcode&, unresolved_str_list&, UnresolvedOpcodeForgeLabel&);
         Script::Statement* _parseFunctionCall(const pos& pos, QString stem, bool is_condition, Script::VariableReference* assign_to = nullptr);
         
         void _openBlock(Script::Block*);
         bool _closeCurrentBlock();
         //
         struct extract_int_result {
            extract_int_result() = delete;
            enum type : int {
               failure,
               success,
               floating_point,  // extracted an integer literal, but it ended with a decimal point
            };
         };
         extract_int_result::type extract_integer_literal_detailed(int32_t& out);
         bool extract_integer_literal(int32_t& out);
         //
         QString extract_operator();
         //
         #pragma region Alias declaration helpers
            struct _allocation_request_type {
               const Script::Namespace* context_namespace = nullptr;
               const OpcodeArgTypeinfo* context_type_info = nullptr;
               const OpcodeArgTypeinfo* member_type_info  = nullptr;

               bool    parse_or_fail(Compiler& compiler, const QString& member_type);
               size_t  max_slots_available() const;
               bool    existing_alias_matches(const Script::Alias& existing) const;
               QString to_alias_target(size_t index) const;
            };
            Script::Alias* _allocate_alias(QString name, const _allocation_request_type&);
            const Script::Alias* _alias_is_explicit_reference_to_allocated(const Script::Alias& new_alias);
            void _store_new_alias(Script::Alias&);
         #pragma endregion
         #pragma region Alt(if) helpers
            void _set_up_branch_conditions_for_alt(Script::Block& alt, bool is_top_level);
         #pragma endregion
         #pragma region Variable declaration helpers
            void _declare_variable(Script::VariableReference& variable, Script::VariableReference* initial, VariableDeclaration::network_enum networking, bool network_specified);
         #pragma endregion
         //
         void _handleKeyword_Alias(const pos start);
         void _handleKeyword_Alt(const pos start);
         void _handleKeyword_AltIf(const pos start);
         void _handleKeyword_Declare(const pos start); // INCOMPLETE
         void _handleKeyword_Do(const pos start);
         void _handleKeyword_End(const pos start);
         void _handleKeyword_Enum(const pos start);
         void _handleKeyword_If(const pos start);
         void _handleKeyword_Inline(const pos start);
         void _handleKeyword_For(const pos start);
         void _handleKeyword_Function(const pos start);
         void _handleKeyword_On(const pos start);
   };
}