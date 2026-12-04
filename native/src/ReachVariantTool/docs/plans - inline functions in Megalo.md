
# Inline functions

Right now, you can't do the following. RVT doesn't support using the `inline` specifier on a user-defined function:

```
do
   global.number[0] = 0

   inline: function foo() -- parse error here
      global.number[0] += 1
   end

   foo()
   foo()
   foo()
   -- desired result: global.number[0] == 3
end
```

There are other gametype-editing tools in the community which allow inline functions.

Right now, if you use those other tools to create a recursive inline function, RVT will crash when trying to decompile that. This is because RVT doesn't guard against recursion in inline triggers.

## Fixing decompilation

I believe the crash is due to the following, though I don't have a testcase on hand to verify with:

* `Decompiler::decompile` (in `decompiler.cpp`) calls `setup_callees` on the `decompile_state` of every real trigger. This is how these triggers knows their callers and callees.

* `Decompiler::decompile` then calls `check_if_is_function` on the `decompile_state` of every trigger. This is where triggers check if they're invoked recursively.

* `Decompiler::decompile` then produces output by looping over all triggers and calling `Trigger::decompile` on them.

* `Trigger::decompile` (in `trigger.cpp`) writes prologue and epilogue content, but calls-super `CodeBlock::decompile` for the trigger body.

* `CodeBlock::decompile` (in `code_block.cpp`) special-cases the "run inline nested trigger" opcode.

The fix for this crash is:

* Add `decompile_state` to opcode-arg-values of type "inline nested trigger" (i.e. `OpcodeArgValueMegaloScope`).

* Scan all actions in `Decompiler::decompile`; for those where `opcode->function == &actionFunction_runInlineTrigger`, dynamic-cast the opcode argument to `OpcodeArgValueMegaloScope`, and generate decompile state the same way we do for real triggers.

* Have `CodeBlock::decompile` check for inline-function-ness the same way it checks for function-ness on "real" triggers. Absent support for inline functions, we could try to decompile an inline function as if it were a non-inlined function.

I don't have a testcase gametype file on hand right now, else I'd have already implemented this fix.

## Implementing compilation

Right now, RVT doesn't have a way to allow multiple Megalo code blocks (be they full triggers or inline-trigger opcode arguments) to share a set of conditions and actions. In fact, all of our gametype-handling code is built for having each code block uniquely own its opcodes; when we load a game variant, we have each `Trigger` and `OpcodeArgValueMegaloScope` heap-allocate copies of the `Opcode`s from the game variant's "all conditions" and "all actions" lists.

That's problem #1, then: no matter what's happening within the compiler, it's going to be trying to store data into something that fundamentally does not support the thing we're trying to do. The only way to solve that would be to modify how game variants are maintained in memory, so that code-blocks store views into the game variant's "all conditions" and "all actions" lists. (The obvious challenge here is that anything which acts on a `CodeBlock`, e.g. a decompiler, will need to be given access to those two lists.)

Once that's done, I expect that the compiler itself would need to be updated to behave as follows:

* After the script is fully parsed, scan through all `Block`s to find inline `function` blocks. When we see such a block with a callee count greater than 1, compile that block's opcodes into the destination "all conditions" and "all actions" lists early (i.e. before anything else), and then have the block retain the ranges within that list (i.e. first condition index, condition count, and ditto for actions).
  
  Then, when we encounter the calls to these inline functions, we can compile in a "run inline trigger" action already knowing the needed condition-and-action ranges. This is the easiest way to ensure we have that knowledge when we need it.

* For an inline-function with only one caller, we'd just compile it as if it were an inline `do` block. For an inline-function with no callers, we just pretend it doesn't exist at all.

Then, we'd just need to adjust the code to no longer prohibit `inline: function`.