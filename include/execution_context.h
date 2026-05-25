#pragma once

#include "ipo_types.h"
#include <vector>
#include <stdexcept>

namespace Inpa {

// ============================================================================
// Execution Context - manages variable scopes and stack
// ============================================================================
class ExecutionContext {
public:
    ExecutionContext(const std::vector<ValueType>& globalTypes,
                     const std::vector<StackEntry>& constPool);

    // Variable access
    StackEntry getVariable(Scope scope, int index) const;
    void setVariable(Scope scope, int index, const StackEntry& value);
    StackEntry createRef(Scope scope, int index);
    void followAndSet(const StackEntry& ref, const StackEntry& value);
    StackEntry followRef(const StackEntry& ref) const;

    // Stack operations
    void push(const StackEntry& entry);
    StackEntry pop();
    StackEntry& top();
    bool stackEmpty() const { return stack.empty(); }
    size_t stackSize() const { return stack.size(); }

    // Convenience pop helpers
    bool popBool();
    int32_t popInt();
    double popReal();
    std::string popString();
    StackEntry popRef();

    // Frame management
    void pushFrame(size_t markerPos, const ReturnAddress& retAddr);
    void popFrame();
    size_t getFrameOffset() const { return frameOffset; }
    void setFrameOffset(size_t offset) { frameOffset = offset; }
    size_t getTopFrameMarker() const;
    bool hasFrames() const { return !callStack.empty(); }

    // Globals access (for screen/state machine sharing)
    std::vector<StackEntry>& getGlobals() { return globals; }
    const std::vector<StackEntry>& getGlobals() const { return globals; }

private:
    // Helpers that take an explicit frame offset for local variable access.
    // Used by followAndSet/followRef to resolve references in the correct
    // (creator) frame when refs are passed across function boundaries.
    StackEntry getLocalVariable(int index, size_t offset) const;
    void setLocalVariable(int index, size_t offset, const StackEntry& value);

    std::vector<StackEntry> globals;
    std::vector<StackEntry> constPool;
    std::vector<StackEntry> stack;
    std::vector<CallFrame> callStack;
    size_t frameOffset = 0;

    void initGlobals(const std::vector<ValueType>& types);
    static StackEntry defaultValue(ValueType type);
};

} // namespace Inpa
