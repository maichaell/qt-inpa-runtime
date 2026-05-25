#include "execution_context.h"
#include <cstring>
#include <sstream>

namespace Inpa {

ExecutionContext::ExecutionContext(const std::vector<ValueType>& globalTypes,
                                   const std::vector<StackEntry>& constants)
    : constPool(constants)
{
    initGlobals(globalTypes);
}

void ExecutionContext::initGlobals(const std::vector<ValueType>& types) {
    for (auto type : types) {
        globals.push_back(defaultValue(type));
    }
}

StackEntry ExecutionContext::defaultValue(ValueType type) {
    switch (type) {
        case ValueType::Bool:   return StackEntry(ValueType::Bool, false);
        case ValueType::Byte:   return StackEntry(ValueType::Byte, static_cast<int32_t>(0));
        case ValueType::Int:    return StackEntry(ValueType::Int, static_cast<int32_t>(0));
        case ValueType::Long:   return StackEntry(ValueType::Long, static_cast<int32_t>(0));
        case ValueType::Real:   return StackEntry(ValueType::Real, 0.0);
        case ValueType::String: return StackEntry(ValueType::String, std::string(""));
        case ValueType::ULong:  return StackEntry(ValueType::ULong, static_cast<int32_t>(0));
        case ValueType::Numeric:return StackEntry(ValueType::Numeric, static_cast<int32_t>(0));
        case ValueType::Object: return StackEntry(ValueType::Object, static_cast<int32_t>(0));
        default:                return StackEntry(ValueType::Void, std::monostate{});
    }
}

StackEntry ExecutionContext::getLocalVariable(int index, size_t offset) const {
    if (offset + index >= stack.size()) {
        std::ostringstream oss;
        oss << "Local index out of bounds: frameOffset=" << offset
            << " index=" << index << " stackSize=" << stack.size();
        throw std::runtime_error(oss.str());
    }
    return stack[offset + index];
}

void ExecutionContext::setLocalVariable(int index, size_t offset, const StackEntry& value) {
    if (offset + index >= stack.size()) {
        std::ostringstream oss;
        oss << "Local index out of bounds (set): frameOffset=" << offset
            << " index=" << index << " stackSize=" << stack.size();
        throw std::runtime_error(oss.str());
    }
    stack[offset + index] = value;
}

StackEntry ExecutionContext::getVariable(Scope scope, int index) const {
    switch (scope) {
        case Scope::Global:
            if (index < 0 || static_cast<size_t>(index) >= globals.size())
                throw std::runtime_error("Global index out of bounds");
            return globals[index];
        case Scope::Const:
            if (index < 0 || static_cast<size_t>(index) >= constPool.size())
                throw std::runtime_error("Const index out of bounds");
            return constPool[index];
        case Scope::Local:
            return getLocalVariable(index, frameOffset);
        case Scope::Screen:
        case Scope::Menu:
        case Scope::StateMachine:
            // Synthetic handle: value = index, with ref info
            {
                StackEntry entry(ValueType::Int, static_cast<int32_t>(index));
                entry.isRef = true;
                entry.refScope = scope;
                entry.refIndex = index;
                return entry;
            }
        default:
            throw std::runtime_error("Unknown scope");
    }
}

void ExecutionContext::setVariable(Scope scope, int index, const StackEntry& value) {
    switch (scope) {
        case Scope::Global:
            if (index < 0 || static_cast<size_t>(index) >= globals.size())
                throw std::runtime_error("Global index out of bounds");
            globals[index] = value;
            break;
        case Scope::Local:
            setLocalVariable(index, frameOffset, value);
            break;
        default:
            throw std::runtime_error("Cannot set variable in this scope");
    }
}

StackEntry ExecutionContext::createRef(Scope scope, int index) {
    StackEntry ref;
    ref.type = ValueType::Object;
    ref.isRef = true;
    ref.refScope = scope;
    ref.refIndex = index;
    // Capture the current frame offset so this reference can be resolved
    // correctly even when passed across function boundaries. For Local
    // scope, refFrameOffset lets followAndSet/followRef use the creator's
    // frame instead of the current (possibly callee) frame.
    ref.refFrameOffset = (scope == Scope::Local) ? frameOffset : 0;
    return ref;
}

void ExecutionContext::followAndSet(const StackEntry& ref, const StackEntry& value) {
    if (!ref.isRef) {
        throw std::runtime_error("Not a reference");
    }
    // For local references, use the frame offset captured at creation time
    // so the reference resolves in the correct (caller) frame even when
    // followAndSet is called from inside a callee.
    if (ref.refScope == Scope::Local) {
        setLocalVariable(ref.refIndex, ref.refFrameOffset, value);
    } else {
        setVariable(ref.refScope, ref.refIndex, value);
    }
}

StackEntry ExecutionContext::followRef(const StackEntry& ref) const {
    if (!ref.isRef) {
        return ref;  // Not a ref, return as-is
    }
    // For local references, use the frame offset captured at creation time
    // so the reference resolves in the correct (caller) frame.
    if (ref.refScope == Scope::Local) {
        return getLocalVariable(ref.refIndex, ref.refFrameOffset);
    }
    return getVariable(ref.refScope, ref.refIndex);
}

size_t ExecutionContext::getTopFrameMarker() const {
    if (callStack.empty()) return 0;
    return callStack.back().markerPosition;
}

void ExecutionContext::push(const StackEntry& entry) {
    stack.push_back(entry);
}

StackEntry ExecutionContext::pop() {
    if (stack.empty()) {
        throw std::runtime_error("Stack underflow");
    }
    auto entry = stack.back();
    stack.pop_back();
    return entry;
}

StackEntry& ExecutionContext::top() {
    if (stack.empty()) {
        throw std::runtime_error("Stack underflow");
    }
    return stack.back();
}

bool ExecutionContext::popBool() {
    return pop().asBool();
}

int32_t ExecutionContext::popInt() {
    return pop().asInt();
}

double ExecutionContext::popReal() {
    return pop().asReal();
}

std::string ExecutionContext::popString() {
    return pop().asString();
}

StackEntry ExecutionContext::popRef() {
    auto entry = pop();
    if (!entry.isRef) {
        // Some bytecode pushes values directly for out params
        // Create a ref-like wrapper
        entry.isRef = true;
    }
    return entry;
}

void ExecutionContext::pushFrame(size_t markerPos, const ReturnAddress& retAddr) {
    // Push a frame onto the call stack. Do NOT change frameOffset here —
    // that only happens when CALL fires, so the caller retains access to
    // its own locals while pushing arguments.
    (void)retAddr;  // Return address is filled in later by opCall
    CallFrame frame;
    frame.markerPosition = markerPos;
    frame.savedFrameOffset = frameOffset;
    callStack.push_back(frame);
}

void ExecutionContext::popFrame() {
    if (callStack.empty()) return;
    auto frame = callStack.back();
    callStack.pop_back();
    // Truncate the value stack back to the marker — drops args + callee locals
    if (stack.size() > frame.markerPosition) {
        stack.resize(frame.markerPosition);
    }
    // Restore the caller's frame offset
    frameOffset = frame.savedFrameOffset;
}

} // namespace Inpa
