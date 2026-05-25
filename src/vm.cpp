#include "vm.h"
#include <QDebug>
#include <QDateTime>
#include <QThread>
#include <QFileInfo>
#include <QApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QLineEdit>
#include <QDialog>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <cmath>

namespace Inpa {

// ============================================================================
// Internal function IDs that the VM handles directly
// ============================================================================
static bool isInternalFunction(uint8_t id) {
    switch (id) {
        case 0x09: case 0x0a:  // settimer, testtimer
        case 0x0b:             // setjobstatus
        case 0x0c: case 0x0d:  // exit, exitwindows
        case 0x0e: case 0x0f:  // scriptselect, scriptchange
        case 0x10:             // select
        case 0x15: case 0x16:  // getapistring, togglelist
        case 0x1b:             // delay
        case 0x1c: case 0x1d:  // getdate, gettime
        case 0x1e: case 0x1f: case 0x20: case 0x21: case 0x22:
        case 0x23: case 0x24: case 0x25:  // string/conversion
        case 0x26: case 0x27: case 0x28: case 0x29: case 0x2a:  // conversion
        case 0x04: case 0x01:  // setscreen, setmenu
        case 0x05: case 0x06: case 0x07: case 0x08:  // state machine
        case 0x11: case 0x12: case 0x13: case 0x14:  // deselect, control, start, stop
        case 0x17: case 0x18:  // printscreen, printfile
        case 0x79: case 0x7a: case 0x7b: case 0x7c:  // file I/O
        // Input functions
        case 0x3e: case 0x3f: case 0x40: case 0x41: case 0x42:
        case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        // Simulation functions
        case 0x5e: case 0x5f:
        // PEM functions
        case 0x2b: case 0x2c: case 0x2d: case 0x2e: case 0x2f:
        case 0x30: case 0x31: case 0x32: case 0x33: case 0x34:
        case 0x35: case 0x36: case 0x37: case 0x38: case 0x39:
        case 0x3a: case 0x3b: case 0x3c: case 0x3d:
        // EDIABAS / INP1 / DTM / SPS / Structure / Array stubs
        case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66:
        case 0x67: case 0x68: case 0x69: case 0x6a: case 0x6b: case 0x6c:
        case 0x6d: case 0x6e: case 0x6f: case 0x70: case 0x71: case 0x72: case 0x73:
        case 0x74: case 0x75: case 0x76: case 0x77: case 0x78:
        case 0x7d: case 0x7e: case 0x7f: case 0x80: case 0x81: case 0x82: case 0x83:
        case 0x84: case 0x85: case 0x86: case 0x87: case 0x88: case 0x89: case 0x8a:
        case 0x8b: case 0x8c: case 0x8d: case 0x8e: case 0x8f: case 0x90: case 0x91:
        case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: case 0x98:
        case 0x99:
        case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f:
            return true;
        default:
            return false;
    }
}

// ============================================================================
// Timer support
// ============================================================================
static QMap<int, QDateTime> timers;

static void setTimer(int num, int ms) {
    timers[num] = QDateTime::currentDateTime().addMSecs(ms);
}

static bool testTimer(int num) {
    if (!timers.contains(num)) return true;
    return QDateTime::currentDateTime() >= timers[num];
}

// ============================================================================
// VM Construction
// ============================================================================

VM::VM(const IpoFile& ipoFile, UIProvider* uiProvider, QObject* parent)
    : QObject(parent)
    , ipo(ipoFile)
    , ui(uiProvider)
{
    globalCtx = std::make_unique<ExecutionContext>(ipo.globals.types, ipo.constants.values);
}

void VM::setSystemFunctionOverride(uint8_t funcId, SystemFuncOverride handler) {
    systemFunctionOverrides[funcId] = handler;
}

// ============================================================================
// Main Entry Point
// ============================================================================

void VM::run() {
    // Find __inpa_startup__ (function ID 0)
    auto it = ipo.functions.find(0);
    if (it != ipo.functions.end()) {
        execute(&it->second, globalCtx.get());
    } else {
        // Fallback: find inpainit directly
        for (const auto& [id, func] : ipo.functions) {
            if (func.header.name == "inpainit" || func.header.name == "__inpa_startup__") {
                execute(&func, globalCtx.get());
                break;
            }
        }
    }
}

// ============================================================================
// Execution Loop
// ============================================================================

void VM::execute(const FunctionBlock* block, ExecutionContext* ctx) {
    if (!block) return;

    qDebug().noquote() << "[TRACE] execute block:" << QString::fromStdString(block->header.name)
             << "instructions:" << block->instructions.size();

    // Save state
    bool savedRunning = state.running;
    const FunctionBlock* savedBlock = state.currentBlock;
    size_t savedIp = state.ip;

    try {
        state.currentBlock = block;
        state.ip = 0;
        state.running = true;

        while (state.running && state.currentBlock) {
            if (state.ip >= state.currentBlock->instructions.size()) {
                // Implicit return when block falls off the end
                doReturn(ctx);
                continue;
            }
            const auto& instr = state.currentBlock->instructions[state.ip];
            executeInstruction(instr, ctx);
        }
    } catch (const std::exception& e) {
        qDebug().noquote() << "[TRACE] EXCEPTION in" << QString::fromStdString(block->header.name)
                 << ":" << e.what();
        emit error(QString("VM Error: %1").arg(e.what()));
    }

    qDebug().noquote() << "[TRACE] execute done:" << QString::fromStdString(block->header.name);

    // Restore state
    state.running = savedRunning;
    state.currentBlock = savedBlock;
    state.ip = savedIp;
}

void VM::executeBlock(const FunctionBlock* block, ExecutionContext* ctx) {
    execute(block, ctx);
}

// ============================================================================
// Instruction Execution
// ============================================================================

void VM::executeInstruction(const Instruction& instr, ExecutionContext* ctx) {
    auto opcode = static_cast<Opcode>(instr.opcode);

    switch (opcode) {
        case Opcode::LOAD:
            opLoad(instr.operand1, instr.operand2, ctx);
            break;
        case Opcode::PUSHREF:
            opPushRef(instr.operand1, instr.operand2, ctx);
            break;
        case Opcode::LOADINOUTREF:
            opLoadInOutRef(instr.operand1, instr.operand2, ctx);
            break;
        case Opcode::NOP:
            break;
        case Opcode::MOVE:
            opMove(instr.operand2, ctx);
            break;
        case Opcode::PUSHR:
            opPushR(instr.operand1, instr.operand2, ctx);
            break;
        case Opcode::PUSHREFSTORE:
            opPushRefStore(instr.operand1, instr.operand2, ctx);
            break;
        case Opcode::ALLOC:
            opAlloc(instr.operand1, ctx);
            break;
        case Opcode::ALU:
            opAlu(instr.operand1, ctx);
            break;
        case Opcode::JMP:
            opJmp(instr.operand2);
            return;  // IP handled by jump
        case Opcode::JMPNZ:
            if (opJmpNZ(instr.operand2)) return;
            break;
        case Opcode::CALL:
            opCall(instr.operand1, instr.operand2, ctx);
            return;  // IP handled by call
        case Opcode::CALLE:
            opCallE(instr.operand2, ctx);
            break;
        case Opcode::RET:
            doReturn(ctx);
            return;  // IP handled by return
        case Opcode::FRAME:
            opFrame(ctx);
            break;
        case Opcode::LOGTABLE:
            opLogTable(instr.operand2, ctx);
            break;
        case Opcode::PUSHIMM:
            opPushImm(instr.operand1, instr.operand2, ctx);
            break;
        default:
            throw std::runtime_error(QString("Unknown opcode: 0x%1")
                .arg(instr.opcode, 2, 16, QChar('0')).toStdString());
    }

    state.ip++;
}

// ============================================================================
// Opcode Implementations
// ============================================================================

Scope VM::decodeScope(uint8_t byte) const {
    if (byte == 0x00) return Scope::Global;
    if (byte == 0x01) return Scope::Const;
    if (byte == 0x02) return Scope::Local;
    if (byte == 0x40) return Scope::Screen;
    if (byte == 0x41) return Scope::Menu;
    if (byte == 0x42) return Scope::StateMachine;
    return Scope::Global;
}

void VM::opLoad(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx) {
    auto scope = decodeScope(operand1);
    auto entry = ctx->getVariable(scope, operand2);
    // Push a copy of the variable's content. Preserve ref metadata so that
    // inout params (which store a ref descriptor in their slot) can be
    // passed through LOAD and still followed by followAndSet / followRef.
    // This matches TypeScript opLoad: { ...entry, flags: 1 } which copies
    // refInfo without clearing it.
    ctx->push(entry);
}

void VM::opPushRef(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx) {
    auto scope = decodeScope(operand1);
    auto ref = ctx->createRef(scope, operand2);
    ctx->push(ref);
}

void VM::opLoadInOutRef(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx) {
    auto scope = decodeScope(operand1);
    // For inout params: the slot contains a ref descriptor.
    // We need to follow it once to get the actual value.
    auto slot = ctx->getVariable(scope, operand2);
    if (slot.isRef) {
        // Use followRef to correctly resolve local references that may
        // have been created in a different frame (captures refFrameOffset).
        auto value = ctx->followRef(slot);
        ctx->push(value);
    } else {
        ctx->push(slot);
    }
}

void VM::opMove(uint16_t operand2, ExecutionContext* ctx) {
    // MOVE (INPA semantics): peek top — if bool, copy to condition register.
    // Then pop exactly operand2 items. MOVE does NOT do assignment;
    // assignment happens in PUSHR / PUSHREFSTORE.
    if (!ctx->stackEmpty()) {
        auto top = ctx->top();
        if (top.type == ValueType::Bool) {
            state.condition = top.asBool() ? 1 : 0;
        }
    }
    for (uint16_t i = 0; i < operand2 && !ctx->stackEmpty(); i++) {
        ctx->pop();
    }
}

void VM::opPushR(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx) {
    // PUSHR: store current top-of-stack into target variable.
    // Stack stays untouched — value remains for MOVE to pop.
    auto scope = decodeScope(operand1);
    if (!ctx->stackEmpty()) {
        auto top = ctx->top();
        ctx->setVariable(scope, operand2, top);
    }
}

void VM::opPushRefStore(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx) {
    // PUSHREFSTORE: variable at (scope, index) is a reference descriptor
    // (passed as out-param). Dereference once and store top-of-stack
    // into the actual destination. Stack stays untouched.
    auto scope = decodeScope(operand1);
    if (!ctx->stackEmpty()) {
        auto top = ctx->top();
        auto slot = ctx->getVariable(scope, operand2);
        if (slot.isRef) {
            // Use followAndSet to correctly resolve local references that may
            // have been created in a different frame (captures refFrameOffset).
            ctx->followAndSet(slot, top);
        }
    }
}

void VM::opAlloc(uint8_t operand1, ExecutionContext* ctx) {
    ValueType type;
    switch (operand1) {
        case 0x50: type = ValueType::Bool; break;
        case 0x51: type = ValueType::Int; break;
        case 0x52: type = ValueType::Byte; break;
        case 0x53: type = ValueType::Long; break;
        case 0x54: type = ValueType::Real; break;
        case 0x55: type = ValueType::String; break;
        case 0x56: type = ValueType::Object; break;
        case 0x57: type = ValueType::ULong; break;
        default: type = ValueType::Int; break;
    }

    StackEntry entry;
    entry.type = type;
    switch (type) {
        case ValueType::Bool: entry.value = false; break;
        case ValueType::Byte:
        case ValueType::Int:
        case ValueType::Long:
        case ValueType::ULong:
        case ValueType::Numeric:
        case ValueType::Object:
            entry.value = static_cast<int32_t>(0);
            break;
        case ValueType::Real:
            entry.value = 0.0;
            break;
        case ValueType::String:
            entry.value = std::string("");
            break;
        default:
            entry.value = std::monostate{};
            break;
    }
    ctx->push(entry);
}

void VM::opAlu(uint8_t operand1, ExecutionContext* ctx) {
    auto op = static_cast<AluOp>(operand1);

    // Unary ops: peek and modify in-place (original INPA VM does not pop)
    if (op == AluOp::NEG || op == AluOp::NOT) {
        auto& top = ctx->top();
        if (op == AluOp::NEG) {
            if (top.type == ValueType::Real) {
                top.value = -top.asReal();
            } else {
                top.value = -top.asInt();
            }
        } else { // NOT
            top.type = ValueType::Bool;
            top.value = !top.asBool();
            state.condition = top.asBool() ? 1 : 0;
        }
        return; // Skip the final push — stack already has the result
    }

    // Binary ops: pop two operands, compute, push result
    auto b = ctx->pop();
    auto a = ctx->pop();
    StackEntry result(ValueType::Int, static_cast<int32_t>(0));

    switch (op) {
        case AluOp::ADD: {
            if (a.type == ValueType::String || b.type == ValueType::String) {
                result.type = ValueType::String;
                result.value = a.asString() + b.asString();
            } else if (a.type == ValueType::Real || b.type == ValueType::Real) {
                result.type = ValueType::Real;
                result.value = a.asReal() + b.asReal();
            } else {
                // Preserve lhs type (Int, Long, Byte, etc.)
                result.type = a.type;
                result.value = a.asInt() + b.asInt();
            }
            break;
        }
        case AluOp::SUB: {
            if (a.type == ValueType::Real || b.type == ValueType::Real) {
                result.type = ValueType::Real;
                result.value = a.asReal() - b.asReal();
            } else {
                result.type = a.type;
                result.value = a.asInt() - b.asInt();
            }
            break;
        }
        case AluOp::MUL: {
            if (a.type == ValueType::Real || b.type == ValueType::Real) {
                result.type = ValueType::Real;
                result.value = a.asReal() * b.asReal();
            } else {
                result.type = a.type;
                result.value = a.asInt() * b.asInt();
            }
            break;
        }
        case AluOp::DIV: {
            if (a.type == ValueType::Real || b.type == ValueType::Real) {
                result.type = ValueType::Real;
                double bv = b.asReal();
                if (bv == 0.0) throw std::runtime_error("Division by zero");
                result.value = a.asReal() / bv;
            } else {
                result.type = a.type;
                int32_t bv = b.asInt();
                if (bv == 0) throw std::runtime_error("Division by zero");
                result.value = a.asInt() / bv;
            }
            break;
        }
        case AluOp::LT: {
            result.type = ValueType::Bool;
            result.value = a.asReal() < b.asReal();
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::GT: {
            result.type = ValueType::Bool;
            result.value = a.asReal() > b.asReal();
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::LE: {
            result.type = ValueType::Bool;
            result.value = a.asReal() <= b.asReal();
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::GE: {
            result.type = ValueType::Bool;
            result.value = a.asReal() >= b.asReal();
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::EQ: {
            result.type = ValueType::Bool;
            if (a.type == ValueType::String || b.type == ValueType::String) {
                result.value = a.asString() == b.asString();
            } else if (a.type == ValueType::Real || b.type == ValueType::Real) {
                result.value = std::abs(a.asReal() - b.asReal()) < 0.0001;
            } else {
                result.value = a.asInt() == b.asInt();
            }
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::NE: {
            result.type = ValueType::Bool;
            if (a.type == ValueType::String || b.type == ValueType::String) {
                result.value = a.asString() != b.asString();
            } else if (a.type == ValueType::Real || b.type == ValueType::Real) {
                result.value = std::abs(a.asReal() - b.asReal()) >= 0.0001;
            } else {
                result.value = a.asInt() != b.asInt();
            }
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::AND: {
            result.type = ValueType::Bool;
            result.value = a.asBool() && b.asBool();
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::OR: {
            result.type = ValueType::Bool;
            result.value = a.asBool() || b.asBool();
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::XOR: {
            result.type = ValueType::Bool;
            result.value = a.asBool() != b.asBool();
            state.condition = result.asBool() ? 1 : 0;
            break;
        }
        case AluOp::BAND: {
            result.type = a.type;
            result.value = a.asInt() & b.asInt();
            break;
        }
        case AluOp::BOR: {
            result.type = a.type;
            result.value = a.asInt() | b.asInt();
            break;
        }
        case AluOp::BXOR: {
            result.type = a.type;
            result.value = a.asInt() ^ b.asInt();
            break;
        }
    }

    ctx->push(result);
}

void VM::opJmp(uint16_t operand2) {
    state.ip = operand2;
}

bool VM::opJmpNZ(uint16_t operand2) {
    // Jump if condition == 0 (INPA semantics: "jump if false")
    if (state.condition == 0) {
        state.ip = operand2;
        return true;
    }
    return false;
}

void VM::opCall(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx) {
    auto target = static_cast<CallTarget>(operand1);

    if (target == CallTarget::UserFunction) {
        auto it = ipo.functions.find(operand2);
        if (it != ipo.functions.end()) {
            qDebug().noquote() << "[TRACE] >>" << QString::fromStdString(it->second.header.name)
                     << "depth=" << callStack.size();
            // The preceding FRAME already pushed a CallFrame with the correct
            // markerPosition (before args were pushed). We now save the return
            // address into the VM's own call stack and set frameOffset to the
            // marker so callee local[0] = first arg.
            CallFrame frame;
            frame.returnAddress.block = state.currentBlock;
            frame.returnAddress.ip = state.ip + 1;
            frame.returnAddress.blockId = state.currentBlock ? state.currentBlock->header.blockId : 0;
            frame.savedFrameOffset = ctx->getFrameOffset();
            frame.markerPosition = ctx->getTopFrameMarker();
            callStack.push_back(frame);

            // Set frameOffset to the marker recorded by FRAME
            ctx->setFrameOffset(ctx->getTopFrameMarker());
            state.currentBlock = &it->second;
            state.ip = 0;
            state.condition = 0;  // Reset condition on function entry (matches INPA VM)
        }
    } else if (target == CallTarget::SystemFunction) {
        callSystemFunction(operand2, ctx);
        // System functions don't do their own RET — pop the frame that
        // the preceding FRAME instruction pushed.
        ctx->popFrame();
        state.ip++;
    }
}

void VM::opCallE(uint16_t operand2, ExecutionContext* ctx) {
    // External DLL call (CALLE / opcode 0x0D).
    // The constant at operand2 is the import descriptor — name + signature.
    // INPA.exe: push the descriptor constant, optionally invoke a registered
    // external handler, then popFrame. We preserve args and provide a hook
    // for native import providers.
    std::string desc;
    if (operand2 < ipo.constants.values.size()) {
        desc = ipo.constants.values[operand2].asString();
    }
    qDebug().noquote() << "[CALLE]" << QString::fromStdString(desc);

    // For now: pop the frame and discard args. A full implementation would
    // parse the descriptor, gather inputs from the frame, call a provider,
    // and write results back through ref slots (same as TypeScript version).
    // Pop the frame that the preceding FRAME instruction pushed
    ctx->popFrame();
}

void VM::doReturn(ExecutionContext* ctx) {
    if (callStack.empty()) {
        state.running = false;
        state.currentBlock = nullptr;
        qDebug().noquote() << "[TRACE] << (top-level return)";
        return;
    }

    auto frame = callStack.back();
    callStack.pop_back();
    // Log return with the function name we're leaving
    if (state.currentBlock) {
        qDebug().noquote() << "[TRACE] <<" << QString::fromStdString(state.currentBlock->header.name)
                 << "depth=" << callStack.size();
    }

    // Pop the frame from ExecutionContext — this truncates the value stack
    // back to markerPosition (dropping args + callee locals) and restores
    // the caller's frameOffset.
    ctx->popFrame();

    state.currentBlock = frame.returnAddress.block;
    state.ip = frame.returnAddress.ip;
    state.condition = 0;  // Reset condition on return (matches INPA VM)
}

void VM::opFrame(ExecutionContext* ctx) {
    // FRAME: snapshot the current stack top as the marker position.
    // Args will be pushed after this. frameOffset is NOT changed here —
    // that happens in CALL so the caller retains access to its locals
    // while pushing arguments.
    ReturnAddress placeholder;  // filled in by opCall
    ctx->pushFrame(ctx->stackSize(), placeholder);
}

void VM::opLogTable(uint16_t operand2, ExecutionContext* ctx) {
    (void)operand2;
    // Logic table lookup - stub. Push a default result so the stack stays balanced.
    qDebug() << "LOGTABLE lookup (stub)";
    ctx->push(StackEntry(ValueType::Long, static_cast<int32_t>(0)));
}

void VM::opPushImm(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx) {
    StackEntry entry;
    switch (operand1) {
        case 0x50:  // Bool
            entry.type = ValueType::Bool;
            entry.value = operand2 != 0;
            break;
        case 0x51:  // Int (signed 16-bit, sign-extended)
            entry.type = ValueType::Int;
            entry.value = static_cast<int32_t>(static_cast<int16_t>(operand2));
            break;
        case 0x52:  // Byte
            entry.type = ValueType::Byte;
            entry.value = static_cast<int32_t>(operand2 & 0xFF);
            break;
        case 0x53:  // Long (signed 16-bit, sign-extended to 32)
            entry.type = ValueType::Long;
            entry.value = static_cast<int32_t>(static_cast<int16_t>(operand2));
            break;
        default:
            // Unknown type marker: treat raw value as int (same as TypeScript)
            entry.type = ValueType::Int;
            entry.value = static_cast<int32_t>(operand2);
            break;
    }
    ctx->push(entry);
}

// ============================================================================
// System Function Dispatch
// ============================================================================

void VM::callSystemFunction(uint8_t funcId, ExecutionContext* ctx) {
    const char* fnName = getSystemFunctionName(funcId);
    qDebug() << "SYSFUNC call:" << funcId << (fnName ? fnName : "UNKNOWN")
             << "stackSize=" << ctx->stackSize();

    // Check for override
    auto it = systemFunctionOverrides.find(funcId);
    if (it != systemFunctionOverrides.end()) {
        it->second(ctx, this);
        return;
    }

    // Check if internal
    if (isInternalFunction(funcId)) {
        handleInternalFunction(funcId, ctx);
        return;
    }

    // Route to UI provider for UI functions
    switch (funcId) {
        case 0x00: {  // setmenutitle
            auto title = ctx->popString();
            ui->setMenuTitle(QString::fromStdString(title));
            break;
        }
        case 0x02: {  // setitem
            auto enabled = ctx->popBool();
            auto text = ctx->popString();
            auto itemNum = ctx->popInt();
            ui->setItem(itemNum, QString::fromStdString(text), enabled);
            break;
        }
        case 0x03: {  // settitle
            auto title = ctx->popString();
            ui->setTitle(QString::fromStdString(title));
            break;
        }
        case 0x1a: {  // setcolor
            auto bg = ctx->popInt();
            auto fg = ctx->popInt();
            ui->setColor(fg, bg);
            break;
        }
        case 0x48: {  // text
            auto txt = ctx->popString();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            ui->text(row, col, QString::fromStdString(txt));
            break;
        }
        case 0x49: {  // textout
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto txt = ctx->popString();
            ui->textOut(QString::fromStdString(txt), row, col);
            break;
        }
        case 0x4a: {  // ftextout
            auto fontAttr = ctx->popInt();
            auto fontSize = ctx->popInt();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto txt = ctx->popString();
            ui->fTextOut(QString::fromStdString(txt), row, col, fontSize, fontAttr);
            break;
        }
        case 0x4b: {  // digitalout
            auto falseText = ctx->popString();
            auto trueText = ctx->popString();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto val = ctx->popBool();
            ui->digitalOut(val, row, col,
                QString::fromStdString(trueText),
                QString::fromStdString(falseText));
            break;
        }
        case 0x4c: {  // analogout
            auto format = ctx->popString();
            auto maxValid = ctx->popReal();
            auto minValid = ctx->popReal();
            auto max = ctx->popReal();
            auto min = ctx->popReal();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto val = ctx->popReal();
            ui->analogOut(val, row, col, min, max, minValid, maxValid,
                QString::fromStdString(format));
            break;
        }
        case 0x4e: {  // hexdump
            auto len = ctx->popInt();
            auto data = ctx->popString();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            ui->hexDump(row, col, QString::fromStdString(data), len);
            break;
        }
        case 0x4f: {  // ftextclear
            auto textAttr = ctx->popInt();
            auto textSize = ctx->popInt();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto txt = ctx->popString();
            ui->fTextClear(QString::fromStdString(txt), row, col, textSize, textAttr);
            break;
        }
        case 0x50: {  // clearrect
            auto height = ctx->popInt();
            auto width = ctx->popInt();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            ui->clearRect(row, col, width, height);
            break;
        }
        case 0x51:  // blankscreen
            ui->blankScreen();
            break;
        case 0x52: {  // messagebox
            auto txt = ctx->popString();
            auto title = ctx->popString();
            qDebug() << "  MESSAGEBOX title='" << QString::fromStdString(title)
                     << "' text='" << QString::fromStdString(txt) << "'";
            // Non-blocking: emit signal instead of modal dialog so script continues
            emit ui->showMessageBox(QString::fromStdString(title), QString::fromStdString(txt));
            break;
        }
        case 0x53: {  // infobox
            auto txt = ctx->popString();
            auto title = ctx->popString();
            ui->infoBox(QString::fromStdString(title), QString::fromStdString(txt));
            break;
        }
        case 0x54: {  // userboxopen(in: int BoxNum, in: int row, in: int col, in: int height, in: int width, in: string TitleStr, in: string TextStr)
            auto textStr = ctx->popString();
            auto titleStr = ctx->popString();
            auto width = ctx->popInt();
            auto height = ctx->popInt();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto boxNum = ctx->popInt();
            (void)textStr; (void)titleStr; (void)width; (void)height; (void)col; (void)row; (void)boxNum;
            break;
        }
        case 0x55: {  // userboxclose(in: int BoxNum)
            ctx->popInt();
            break;
        }
        case 0x56: {  // userboxftextout(in: int BoxNum, in: string Text, in: int Row, in: int Col, in: int ForeColor, in: int BackColor)
            auto bg = ctx->popInt();
            auto fg = ctx->popInt();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto text = ctx->popString();
            auto boxNum = ctx->popInt();
            (void)bg; (void)fg; (void)col; (void)row; (void)text; (void)boxNum;
            break;
        }
        case 0x57: {  // userboxclear(in: int BoxNum)
            ctx->popInt();
            break;
        }
        case 0x58: {  // userboxsetcolor(in: int BoxNum, in: int ForeColor, in: int BackColor)
            auto bg = ctx->popInt();
            auto fg = ctx->popInt();
            auto boxNum = ctx->popInt();
            (void)bg; (void)fg; (void)boxNum;
            break;
        }
        case 0x59: {  // winhelp(in: string helpfile)
            ctx->popString();
            break;
        }
        case 0x5a: {  // winhelpkey(in: string helpfile, in: string key)
            ctx->popString();
            ctx->popString();
            break;
        }
        case 0x5b: {  // callwin(in: string cmdline)
            ctx->popString();
            break;
        }
        case 0x5c: {  // viewopen(in: string FileNameStr, in: string TitleStr)
            ctx->popString();
            ctx->popString();
            break;
        }
        case 0x5d:  // viewclose()
            break;
        case 0x3e: {  // getinputstate(out: int InputState)
            auto outRef = ctx->pop();
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            break;
        }
        case 0x4d: {  // multianalogout(in: real val, in: int row, in: int col, in: real min, in: real max, in: real minvalid, in: real maxvalid, in: string format, in: int mode)
            auto mode = ctx->popInt();
            auto format = ctx->popString();
            auto maxValid = ctx->popReal();
            auto minValid = ctx->popReal();
            auto max = ctx->popReal();
            auto min = ctx->popReal();
            auto col = ctx->popInt();
            auto row = ctx->popInt();
            auto val = ctx->popReal();
            (void)mode;
            ui->analogOut(val, row, col, min, max, minValid, maxValid, QString::fromStdString(format));
            break;
        }
        case 0xa1: {  // setitemrepeat
            auto enabled = ctx->popBool();
            auto itemNum = ctx->popInt();
            ui->setItemRepeat(itemNum, enabled);
            break;
        }
        default:
            qDebug() << "  UNHANDLED UI function:" << funcId
                     << getSystemFunctionName(funcId);
            break;
    }
}

// ============================================================================
// Internal Functions
// ============================================================================

void VM::handleInternalFunction(uint8_t funcId, ExecutionContext* ctx) {
    const char* fnName = getSystemFunctionName(funcId);
    qDebug() << "INTERNAL call:" << funcId << (fnName ? fnName : "UNKNOWN")
             << "stackSize=" << ctx->stackSize();

    switch (funcId) {
        case 0x09: {  // settimer
            auto ms = ctx->popInt();
            auto num = ctx->popInt();
            setTimer(num, ms);
            break;
        }
        case 0x0a: {  // testtimer(in: int timernum, out: bool expiredflag)
            auto outRef = ctx->pop();   // out: bool expiredflag
            auto num = ctx->popInt();   // in: int timernum
            bool expired = testTimer(num);
            ctx->followAndSet(outRef, StackEntry(ValueType::Bool, expired));
            break;
        }
        case 0x0c:  // exit
            emit scriptExit();
            state.running = false;
            break;
        case 0x0d:  // exitwindows
            emit scriptExit();
            state.running = false;
            break;
        case 0x1b: {  // delay
            auto ms = ctx->popInt();
            QThread::msleep(ms);
            break;
        }
        case 0x1c: {  // getdate(out: string date)
            auto outRef = ctx->pop();
            auto date = QDateTime::currentDateTime().toString("dd.MM.yyyy").toStdString();
            ctx->followAndSet(outRef, StackEntry(ValueType::String, date));
            break;
        }
        case 0x1d: {  // gettime(out: string time)
            auto outRef = ctx->pop();
            auto time = QDateTime::currentDateTime().toString("hh:mm:ss").toStdString();
            ctx->followAndSet(outRef, StackEntry(ValueType::String, time));
            break;
        }
        case 0x1e: {  // realtostring(in: real value, in: string format, out: string result)
            auto outRef = ctx->pop();      // out: string result
            auto format = ctx->popString(); // in: string format
            auto val = ctx->popReal();      // in: real value
            char buf[64];
            std::snprintf(buf, sizeof(buf), format.c_str(), val);
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string(buf)));
            break;
        }
        case 0x1f: {  // stringtoreal(in: string value, out: real result)
            auto outRef = ctx->pop();      // out: real result
            auto str = ctx->popString();   // in: string value
            double result = 0.0;
            try { result = std::stod(str); } catch (...) {}
            ctx->followAndSet(outRef, StackEntry(ValueType::Real, result));
            break;
        }
        case 0x20: {  // inttostring(in: int value, out: string result)
            auto outRef = ctx->pop();      // out: string result
            auto val = ctx->popInt();      // in: int value
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::to_string(val)));
            break;
        }
        case 0x21: {  // stringtoint(in: string value, out: int result)
            auto outRef = ctx->pop();      // out: int result
            auto str = ctx->popString();   // in: string value
            int32_t result = 0;
            try { result = std::stoi(str); } catch (...) {}
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, result));
            break;
        }
        case 0x22: {  // hexconvert(in: string HexString, out: int high, out: int mid, out: int low, out: int seg)
            auto outSeg = ctx->pop();      // out: int seg
            auto outLow = ctx->pop();      // out: int low
            auto outMid = ctx->pop();      // out: int mid
            auto outHigh = ctx->pop();     // out: int high
            auto hexStr = ctx->popString(); // in: string HexString
            (void)hexStr;
            ctx->followAndSet(outHigh, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            ctx->followAndSet(outMid, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            ctx->followAndSet(outLow, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            ctx->followAndSet(outSeg, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            break;
        }
        case 0x23: {  // strcat(out: string dest, in: string left, in: string right)
            auto right = ctx->popString(); // in: string right
            auto left = ctx->popString();  // in: string left
            auto outRef = ctx->pop();      // out: string dest
            ctx->followAndSet(outRef, StackEntry(ValueType::String, left + right));
            break;
        }
        case 0x24: {  // strlen(out: int length, in: string str)
            auto str = ctx->popString();   // in: string str
            auto outRef = ctx->pop();      // out: int length
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(str.length())));
            break;
        }
        case 0x25: {  // midstr(out: string result, in: string str, in: int start, in: int length)
            auto len = ctx->popInt();      // in: int length
            auto start = ctx->popInt();    // in: int start
            auto str = ctx->popString();   // in: string str
            auto outRef = ctx->pop();      // out: string result
            std::string result;
            if (start >= 0 && start < static_cast<int>(str.length())) {
                result = str.substr(start, len);
            }
            ctx->followAndSet(outRef, StackEntry(ValueType::String, result));
            break;
        }
        case 0x26: {  // realtoint(in: real value, out: int result)
            auto outRef = ctx->pop();      // out: int result
            auto val = ctx->popReal();     // in: real value
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(val)));
            break;
        }
        case 0x27: {  // inttoreal(in: int value, out: real result)
            auto outRef = ctx->pop();      // out: real result
            auto val = ctx->popInt();      // in: int value
            ctx->followAndSet(outRef, StackEntry(ValueType::Real, static_cast<double>(val)));
            break;
        }
        case 0x28: {  // bytetoint(in: byte value, out: int result)
            auto outRef = ctx->pop();      // out: int result
            auto val = ctx->popInt();      // in: byte value
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, val & 0xFF));
            break;
        }
        case 0x29: {  // inttolong(in: int value, out: long result)
            auto outRef = ctx->pop();      // out: long result
            auto val = ctx->popInt();      // in: int value
            ctx->followAndSet(outRef, StackEntry(ValueType::Long, val));
            break;
        }
        case 0x2a: {  // longtoreal(in: long value, out: real result)
            auto outRef = ctx->pop();      // out: real result
            auto val = ctx->popInt();      // in: long value
            ctx->followAndSet(outRef, StackEntry(ValueType::Real, static_cast<double>(val)));
            break;
        }
        case 0x04: {  // setscreen
            auto cyclic = ctx->popBool();
            auto handle = ctx->popRef();
            setScreen(handle.asInt(), cyclic);
            break;
        }
        case 0x01: {  // setmenu
            auto handle = ctx->popInt();
            setMenu(handle);
            break;
        }
        case 0x05: {  // setstatemachine
            auto handle = ctx->popInt();
            setStateMachine(handle);
            break;
        }
        case 0x06: {  // setstate(in: STATE handle)
            auto handle = ctx->popInt();
            setState(QString::number(handle));
            break;
        }
        case 0x07: {  // callstatemachine
            auto handle = ctx->popInt();
            callStateMachine(handle);
            break;
        }
        case 0x08:  // returnstatemachine
            returnStateMachine();
            break;
        case 0x0b: {  // setjobstatus(in: int JobStatus)
            ctx->popInt();
            break;
        }
        case 0x0e: {  // scriptselect(in: string ScriptSelectIniFile)
            ctx->popString();
            break;
        }
        case 0x0f: {  // scriptchange(in: string NewScriptFile)
            ctx->popString();
            break;
        }
        case 0x10: {  // select(in: bool MultipleSelectFlag)
            ctx->popBool();
            break;
        }
        case 0x11:  // deselect
        case 0x12:  // control
        case 0x13:  // start
        case 0x14:  // stop
            break;

        // ================================================================
        // Print functions (stubs)
        // ================================================================
        case 0x17: {  // printscreen(in: string PrinterName)
            ctx->popString();
            qDebug() << "[PRINT] printscreen - not implemented";
            break;
        }
        case 0x18: {  // printfile(in: string FileNameStr, in: string PrinterName)
            ctx->popString();
            ctx->popString();
            qDebug() << "[PRINT] printfile - not implemented";
            break;
        }

        // ================================================================
        // PEM functions (factory label printing - stubs)
        // ================================================================
        case 0x2b: {  // PEMInitialisiere(in: string WinEldiVersion, in: string TestStand, in: string RechnerNr)
            ctx->popString(); ctx->popString(); ctx->popString();
            qDebug() << "[PEM] PEMInitialisiere - stub";
            break;
        }
        case 0x2c: {  // PEMProtokollKopf(in: string FormularName)
            ctx->popString();
            qDebug() << "[PEM] PEMProtokollKopf - stub";
            break;
        }
        case 0x2d:  // PEMProtokollZeile
        case 0x2e:  // PEMSGZ_Kopfzeile
        case 0x2f:  // PEMTrennLinie
        case 0x30:  // PEMEndLinie
            qDebug() << "[PEM]" << getSystemFunctionName(funcId) << "- stub";
            break;
        case 0x31:  // PEMLoescheTabZeilenPuffer
        case 0x32:  // PEMUebertrageTabZeilenPuffer
        case 0x33:  // PEMProtokollAusgabe
        case 0x34:  // PEMDruckeEtikett
        case 0x35:  // PEMPrintFormular
        case 0x36:  // PEMPrinter_ff
            qDebug() << "[PEM]" << getSystemFunctionName(funcId) << "- stub";
            break;
        case 0x37: {  // PEMLoad_formular(in: string FormularName, out: bool Result)
            auto outRef = ctx->pop();
            ctx->popString();
            ctx->followAndSet(outRef, StackEntry(ValueType::Bool, false));
            qDebug() << "[PEM] PEMLoad_formular - stub";
            break;
        }
        case 0x38:  // PEMDefault_besetzen(out: bool Result)
        case 0x39:  // PEMWrite_druckfeld(out: bool Result, ...)
        case 0x3a:  // PEMForget_formular(out: bool Result)
        case 0x3b:  // PEMDefault_besetzen(out: bool Result)
        case 0x3c:  // PEMForget_formular(out: bool Result)
        case 0x3d: {  // PEMWrite_druckfeld(out: bool Result, in: string FieldName, in: string Value)
            auto outRef = ctx->pop();
            ctx->followAndSet(outRef, StackEntry(ValueType::Bool, false));
            qDebug() << "[PEM]" << getSystemFunctionName(funcId) << "- stub";
            break;
        }

        // ================================================================
        // Input functions
        // ================================================================
        case 0x3e: {  // getinputstate(out: int InputState)
            auto outRef = ctx->pop();
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(lastInputState)));
            break;
        }
        case 0x3f:  // inputtext(out: string text, in: string Title, in: string Text)
            showInputDialogText(ctx);
            break;
        case 0x40:  // inputnum(out: real val, in: string BoxTitle, in: string BoxText, in: real minval, in: real maxval)
            showInputDialogNum(ctx);
            break;
        case 0x41:  // inputhex(out: string hex, in: string Title, in: string Text, in: string Min, in: string Max)
            showInputDialogHex(ctx);
            break;
        case 0x42:  // inputdigital(out: int value, in: string Title, in: string Text, in: string OffText, in: string OnText)
            showInputDialogDigital(ctx);
            break;
        case 0x43:  // input2text(out: string str1, out: string str2, in: string BoxTitle, in: string BoxText, in: string BoxStr1, in: string BoxStr2)
            showInputDialog2Text(ctx);
            break;
        case 0x44:  // input2hexnum(out: string hexstr, out: int num, ...)
            showInputDialog2HexNum(ctx);
            break;
        case 0x45:  // input2hex(out: string hexstr1, out: string hexstr2, ...)
            showInputDialog2Hex(ctx);
            break;
        case 0x46:  // input2int(out: int val1, out: int val2, ...)
            showInputDialog2Int(ctx);
            break;
        case 0x47:  // input2hexnum (alias - some scripts use this)
            showInputDialog2HexNum(ctx);
            break;

        // ================================================================
        // Simulation functions
        // ================================================================
        case 0x5e:  // simnum(out: real val, in: string BoxTitle, in: string BoxText, in: real minval, in: real maxval)
            showSimNum(ctx);
            break;
        case 0x5f:  // simdigital(out: bool val, in: string BoxTitle, in: string BoxText, in: string FalseStr, in: string TrueStr)
            showSimDigital(ctx);
            break;

        case 0x15: {  // getapistring(in: bool ArgNumFlag, in: bool FullScreenFlag, out: string ApiString)
            auto outRef = ctx->pop();   // out: string ApiString
            ctx->popBool();             // in: bool FullScreenFlag
            ctx->popBool();             // in: bool ArgNumFlag
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("")));
            break;
        }
        case 0x16: {  // togglelist(in: bool MultipleSelectFlag, in: bool ArgNumFlag, out: string ApiToggleString)
            auto outRef = ctx->pop();   // out: string
            ctx->popBool();             // in: bool ArgNumFlag
            ctx->popBool();             // in: bool MultipleSelectFlag
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("")));
            break;
        }

        // ================================================================
        // EDIABAS (INPA) - NOT CONNECTED (stubs with logging)
        // ================================================================
        case 0x60:  // INPAapiInit
            qDebug() << "[EDIABAS][STUB] INPAapiInit() - no EDIABAS connection";
            break;
        case 0x61:  // INPAapiEnd
            qDebug() << "[EDIABAS][STUB] INPAapiEnd() - no EDIABAS connection";
            break;
        case 0x62: {  // INPAapiJob(in: string ecu, in: string job, in: string arg1, in: string arg2)
            auto arg2 = ctx->popString();
            auto arg1 = ctx->popString();
            auto job = ctx->popString();
            auto ecu = ctx->popString();
            if (!ecu.empty()) lastSgbd = ecu;
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiJob(ecu=" << QString::fromStdString(ecu)
                     << ", job=" << QString::fromStdString(job)
                     << ", arg1=" << QString::fromStdString(arg1)
                     << ", arg2=" << QString::fromStdString(arg2)
                     << ") - no EDIABAS connection";
            break;
        }
        case 0x63: {  // INPAapiResultText(out: string ResultText, in: string apiResult, in: int apiSet, in: string format)
            auto format = ctx->popString();
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outRef = ctx->pop();  // out: string ResultText
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiResultText(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ", format='" << QString::fromStdString(format)
                     << "') -> '' (no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("")));
            break;
        }
        case 0x64: {  // INPAapiResultInt(out: int ResultInt, in: string apiResult, in: int apiSet)
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outRef = ctx->pop();  // out: int ResultInt
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiResultInt(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ") -> 0 (no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            break;
        }
        case 0x65: {  // INPAapiResultSets(out: int sets)
            auto outRef = ctx->pop();
            qDebug() << "[EDIABAS][STUB] INPAapiResultSets() -> 0 (no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            break;
        }
        case 0x66: {  // INPAapiResultDigital(out: bool ResultValue, in: string apiResult, in: int apiSet)
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outRef = ctx->pop();  // out: bool ResultValue
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiResultDigital(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ") -> false (no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x67: {  // INPAapiResultAnalog(out: real ResultValue, in: string apiResult, in: int apiSet)
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outRef = ctx->pop();  // out: real ResultValue
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiResultAnalog(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ") -> 0.0 (no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::Real, 0.0));
            break;
        }
        case 0x68: {  // INPAapiResultBinary(in: string apiResult, in: int apiSet)
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiResultBinary(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ") - no EDIABAS connection";
            break;
        }
        case 0x69: {  // INPAapiCheckJobStatus(in: string refStr)
            auto refStr = ctx->popString();
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiCheckJobStatus(expected='" << QString::fromStdString(refStr)
                     << "') - no EDIABAS connection";
            break;
        }
        case 0x6a: {  // INPAapiFsLesen2(in: string ecu, in: string fileName)
            auto fileName = ctx->popString();
            auto ecu = ctx->popString();
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiFsLesen2(ecu=" << QString::fromStdString(ecu)
                     << ", file=" << QString::fromStdString(fileName)
                     << ") - no EDIABAS connection";
            break;
        }
        case 0x6b: {  // INPAapiFsLesen(in: string ecu, in: string fileName)
            auto fileName = ctx->popString();
            auto ecu = ctx->popString();
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiFsLesen(ecu=" << QString::fromStdString(ecu)
                     << ", file=" << QString::fromStdString(fileName)
                     << ") - no EDIABAS connection";
            break;
        }
        case 0x6c: {  // INPAapiFsMode(in: int fsMode, in: string fsFileMode, in: string preInfoFile, in: string postInfoFile, in: string apiFsJobName)
            auto apiFsJobName = ctx->popString();
            auto postInfoFile = ctx->popString();
            auto preInfoFile = ctx->popString();
            auto fsFileMode = ctx->popString();
            auto fsMode = ctx->popInt();
            qDebug().noquote() << "[EDIABAS][STUB] INPAapiFsMode(mode=" << fsMode
                     << ", fileMode=" << QString::fromStdString(fsFileMode)
                     << ", job=" << QString::fromStdString(apiFsJobName)
                     << ") - no EDIABAS connection";
            break;
        }

        // ================================================================
        // INP1 - NOT CONNECTED (stubs with logging)
        // ================================================================
        case 0x6d: {  // INP1apiInit(out: bool rc)
            auto outRef = ctx->pop();
            qDebug() << "[INP1][STUB] INP1apiInit() -> false (no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x6e:  // INP1apiEnd
            qDebug() << "[INP1][STUB] INP1apiEnd() - no EDIABAS connection";
            break;
        case 0x6f: {  // INP1apiJob(in: string ecu, in: string job, in: string arg1, in: string arg2)
            auto arg2 = ctx->popString();
            auto arg1 = ctx->popString();
            auto job = ctx->popString();
            auto ecu = ctx->popString();
            qDebug().noquote() << "[INP1][STUB] INP1apiJob(ecu=" << QString::fromStdString(ecu)
                     << ", job=" << QString::fromStdString(job)
                     << ", arg1=" << QString::fromStdString(arg1)
                     << ", arg2=" << QString::fromStdString(arg2)
                     << ") - no EDIABAS connection";
            break;
        }
        case 0x70: {  // INP1apiState(out: int ApiState)
            auto outRef = ctx->pop();
            qDebug() << "[INP1][STUB] INP1apiState() -> 2 (error, no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(2)));  // 2 = error
            break;
        }
        case 0x71: {  // INP1apiResultText(out: bool rc, out: string ResultText, in: string apiResult, in: int apiSet, in: string format)
            auto format = ctx->popString();
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outStr = ctx->pop();   // out: string ResultText
            auto outRc = ctx->pop();    // out: bool rc
            qDebug().noquote() << "[INP1][STUB] INP1apiResultText(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ", format='" << QString::fromStdString(format)
                     << "') -> false, '' (no EDIABAS connection)";
            ctx->followAndSet(outStr, StackEntry(ValueType::String, std::string("")));
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x72: {  // INP1apiResultInt(out: bool rc, out: int ResultInt, in: string apiResult, in: int apiSet)
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outInt = ctx->pop();   // out: int ResultInt
            auto outRc = ctx->pop();    // out: bool rc
            qDebug().noquote() << "[INP1][STUB] INP1apiResultInt(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ") -> false, 0 (no EDIABAS connection)";
            ctx->followAndSet(outInt, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x73: {  // INP1apiResultSets(out: bool rc, out: int sets)
            auto outSets = ctx->pop();  // out: int sets
            auto outRc = ctx->pop();    // out: bool rc
            qDebug() << "[INP1][STUB] INP1apiResultSets() -> false, 0 (no EDIABAS connection)";
            ctx->followAndSet(outSets, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x74: {  // INP1apiResultReal(out: bool rc, out: real ResultValue, in: string apiResult, in: int apiSet)
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outReal = ctx->pop();  // out: real ResultValue
            auto outRc = ctx->pop();    // out: bool rc
            qDebug().noquote() << "[INP1][STUB] INP1apiResultReal(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ") -> false, 0.0 (no EDIABAS connection)";
            ctx->followAndSet(outReal, StackEntry(ValueType::Real, 0.0));
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x75: {  // INP1apiResultBinary(out: bool rc, in: string apiResult, in: int apiSet)
            auto apiSet = ctx->popInt();
            auto apiResult = ctx->popString();
            auto outRc = ctx->pop();    // out: bool rc
            qDebug().noquote() << "[INP1][STUB] INP1apiResultBinary(result='" << QString::fromStdString(apiResult)
                     << "', set=" << apiSet << ") -> false (no EDIABAS connection)";
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x76: {  // INP1apiErrorCode(out: int ErrorCode)
            auto outRef = ctx->pop();
            qDebug() << "[INP1][STUB] INP1apiErrorCode() -> -1 (no EDIABAS connection)";
            ctx->followAndSet(outRef, StackEntry(ValueType::Int, static_cast<int32_t>(-1)));
            break;
        }
        case 0x77: {  // INP1apiErrorText(out: string ErrorText)
            auto outRef = ctx->pop();
            qDebug() << "[INP1][STUB] INP1apiErrorText() -> 'No EDIABAS connection'";
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("No EDIABAS connection")));
            break;
        }
        case 0x78: {  // GetBinaryDataString(out: string DataString, out: int DataStringLen)
            auto outLen = ctx->pop();   // out: int DataStringLen
            auto outStr = ctx->pop();   // out: string DataString
            qDebug() << "[INP1][STUB] GetBinaryDataString() -> '', 0 (no EDIABAS connection)";
            ctx->followAndSet(outLen, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            ctx->followAndSet(outStr, StackEntry(ValueType::String, std::string("")));
            break;
        }

        // ================================================================
        // File I/O
        // ================================================================
        case 0x79: {  // fileopen(in: string FileName, in: string OpenMode)
            auto openMode = ctx->popString();
            auto fileName = ctx->popString();

            // Close any previously open file
            openFile.reset();

            // Resolve path - try absolute first, then relative to basePath
            QString filePath = QString::fromStdString(fileName);
            // Normalize Windows backslashes
            filePath.replace('\\', '/');

            QFile* file = new QFile();
            // Try absolute path first
            if (QFile::exists(filePath)) {
                file->setFileName(filePath);
            } else if (!basePath.isEmpty()) {
                // Try relative to basePath
                QString resolved = basePath + "/" + filePath;
                if (QFile::exists(resolved)) {
                    file->setFileName(resolved);
                } else {
                    // Try just the filename in basePath
                    QFileInfo fi(filePath);
                    resolved = basePath + "/" + fi.fileName();
                    file->setFileName(resolved);
                }
            } else {
                file->setFileName(filePath);
            }

            // Determine open mode
            QIODevice::OpenMode qMode = QIODevice::ReadOnly | QIODevice::Text;
            QString modeStr = QString::fromStdString(openMode).toLower();
            if (modeStr.contains('w')) {
                qMode = QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate;
            } else if (modeStr.contains('a')) {
                qMode = QIODevice::Append | QIODevice::Text;
            }

            if (file->open(qMode)) {
                openFile = std::make_unique<FileHandle>();
                openFile->file.reset(file);
                openFile->stream = std::make_unique<QTextStream>(openFile->file.get());
                openFile->mode = modeStr;
                qDebug() << "FILEOPEN:" << file->fileName() << "mode:" << modeStr;
            } else {
                qDebug() << "FILEOPEN FAILED:" << file->fileName() << file->errorString();
                delete file;
            }
            break;
        }
        case 0x7a:  // fileclose()
            if (openFile) {
                qDebug() << "FILECLOSE:" << openFile->file->fileName();
            }
            openFile.reset();
            break;
        case 0x7b: {  // filewrite(in: string str)
            auto str = ctx->popString();
            if (openFile && openFile->stream) {
                *openFile->stream << QString::fromStdString(str) << "\n";
                openFile->stream->flush();
            }
            break;
        }
        case 0x7c: {  // fileread(out: string str, out: bool EOF)
            auto outEof = ctx->pop();   // out: bool EOF
            auto outStr = ctx->pop();   // out: string str

            if (openFile && openFile->stream && !openFile->stream->atEnd()) {
                QString line = openFile->stream->readLine();
                ctx->followAndSet(outStr, StackEntry(ValueType::String, line.toStdString()));
                ctx->followAndSet(outEof, StackEntry(ValueType::Bool, false));
            } else {
                ctx->followAndSet(outStr, StackEntry(ValueType::String, std::string("")));
                ctx->followAndSet(outEof, StackEntry(ValueType::Bool, true));
            }
            break;
        }

        // ================================================================
        // DTM - Diagnostic Test Manager stubs (not implemented)
        // ================================================================
        case 0x7d: {  // DTMFindLogUnit(out: bool rc, in: string LogUnit)
            auto logUnit = ctx->popString();
            auto outRc = ctx->pop();
            qDebug().noquote() << "[DTM][STUB] DTMFindLogUnit(logUnit=" << QString::fromStdString(logUnit) << ") -> false";
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x7e: {  // DTMGetSGVar(out: string SGVar, in: string SGArt)
            auto sgArt = ctx->popString();
            auto outRef = ctx->pop();
            qDebug().noquote() << "[DTM][STUB] DTMGetSGVar(sgArt=" << QString::fromStdString(sgArt) << ") -> ''";
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("")));
            break;
        }
        case 0x7f: {  // DTMGetSGArt(out: string SGArt, in: string SGVar)
            auto sgVar = ctx->popString();
            auto outRef = ctx->pop();
            qDebug().noquote() << "[DTM][STUB] DTMGetSGArt(sgVar=" << QString::fromStdString(sgVar) << ") -> ''";
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("")));
            break;
        }
        case 0x80: {  // DTMGetVarWert(out: string VarWert, in: string VarName)
            auto varName = ctx->popString();
            auto outRef = ctx->pop();
            qDebug().noquote() << "[DTM][STUB] DTMGetVarWert(var=" << QString::fromStdString(varName) << ") -> ''";
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("")));
            break;
        }
        case 0x81: {  // DTMSetupGetVarWert(out: string VarWert, in: string VarName)
            auto varName = ctx->popString();
            auto outRef = ctx->pop();
            qDebug().noquote() << "[DTM][STUB] DTMSetupGetVarWert(var=" << QString::fromStdString(varName) << ") -> ''";
            ctx->followAndSet(outRef, StackEntry(ValueType::String, std::string("")));
            break;
        }
        case 0x82:  // DTMSetupGetStartPosition
            qDebug() << "[DTM][STUB] DTMSetupGetStartPosition - not implemented";
            break;
        case 0x83: {  // DTMSetupGetNextAssoc(out: bool rc, inout: string VarName, inout: string VarWert)
            auto varWertRef = ctx->pop();  // inout: string VarWert
            auto varNameRef = ctx->pop();  // inout: string VarName
            auto rcRef = ctx->pop();       // out: bool rc
            qDebug() << "[DTM][STUB] DTMSetupGetNextAssoc -> false (not implemented)";
            ctx->followAndSet(rcRef, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x84: {  // DTMLogUnitEintragen(in: string LogUnit)
            auto logUnit = ctx->popString();
            qDebug().noquote() << "[DTM][STUB] DTMLogUnitEintragen(logUnit=" << QString::fromStdString(logUnit) << ") - not implemented";
            break;
        }
        case 0x85: {  // DTMSGEintragen(in: string SGArt, in: string SGVar)
            auto sgVar = ctx->popString();
            auto sgArt = ctx->popString();
            qDebug().noquote() << "[DTM][STUB] DTMSGEintragen(sgArt=" << QString::fromStdString(sgArt)
                     << ", sgVar=" << QString::fromStdString(sgVar) << ") - not implemented";
            break;
        }
        case 0x86:  // DTMLoescheAuftrag
            qDebug() << "[DTM][STUB] DTMLoescheAuftrag - not implemented";
            break;
        case 0x87: {  // DTMVariableEintragen(in: string VarName, in: string VarWert)
            auto varWert = ctx->popString();
            auto varName = ctx->popString();
            qDebug().noquote() << "[DTM][STUB] DTMVariableEintragen(var=" << QString::fromStdString(varName)
                     << ", wert=" << QString::fromStdString(varWert) << ") - not implemented";
            break;
        }
        case 0x88: {  // DTMVariableLoeschen(out: bool rc, in: string VarName)
            auto varName = ctx->popString();
            auto outRc = ctx->pop();
            qDebug().noquote() << "[DTM][STUB] DTMVariableLoeschen(var=" << QString::fromStdString(varName) << ") -> false";
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }
        case 0x89:  // DTMLoescheAlleVariablen
            qDebug() << "[DTM][STUB] DTMLoescheAlleVariablen - not implemented";
            break;
        case 0x8a: {  // DTMSetupVariableEintragen(in: string VarName, in: string VarWert)
            auto varWert = ctx->popString();
            auto varName = ctx->popString();
            qDebug().noquote() << "[DTM][STUB] DTMSetupVariableEintragen(var=" << QString::fromStdString(varName)
                     << ", wert=" << QString::fromStdString(varWert) << ") - not implemented";
            break;
        }
        case 0x8b: {  // DTMSetupVariableLoeschen(out: bool rc, in: string VarName)
            auto varName = ctx->popString();
            auto outRc = ctx->pop();
            qDebug().noquote() << "[DTM][STUB] DTMSetupVariableLoeschen(var=" << QString::fromStdString(varName) << ") -> false";
            ctx->followAndSet(outRc, StackEntry(ValueType::Bool, false));
            break;
        }

        // ================================================================
        // String Array - real implementation
        // ================================================================
        case 0x8c: {  // StrArrayCreate(out: bool rc, out: int hStrArray)
            auto hArrayRef = ctx->pop();   // out: int hStrArray
            auto rcRef = ctx->pop();       // out: bool rc
            int32_t handle = nextStringArrayHandle++;
            stringArrays[handle] = StringArray();
            ctx->followAndSet(hArrayRef, StackEntry(ValueType::Int, handle));
            ctx->followAndSet(rcRef, StackEntry(ValueType::Bool, true));
            qDebug() << "  StrArrayCreate handle=" << handle;
            break;
        }
        case 0x8d: {  // StrArrayDestroy(in: int hStrArray)
            auto hArray = ctx->popInt();
            stringArrays.erase(hArray);
            break;
        }
        case 0x8e: {  // StrArrayWrite(in: int hStrArray, in: int index, in: string str)
            auto str = ctx->popString();
            auto index = ctx->popInt();
            auto hArray = ctx->popInt();
            auto it = stringArrays.find(hArray);
            if (it != stringArrays.end()) {
                if (index >= static_cast<int>(it->second.elements.size())) {
                    it->second.elements.resize(index + 1);
                }
                it->second.elements[index] = str;
            }
            break;
        }
        case 0x8f: {  // StrArrayRead(in: int hStrArray, in: int index, out: string str)
            auto strRef = ctx->pop();      // out: string
            auto index = ctx->popInt();
            auto hArray = ctx->popInt();
            std::string result;
            auto it = stringArrays.find(hArray);
            if (it != stringArrays.end() && index >= 0 &&
                index < static_cast<int>(it->second.elements.size())) {
                result = it->second.elements[index];
            }
            ctx->followAndSet(strRef, StackEntry(ValueType::String, result));
            break;
        }
        case 0x90: {  // StrArrayGetElementCount(in: int hStrArray, out: int count)
            auto countRef = ctx->pop();    // out: int
            auto hArray = ctx->popInt();
            int32_t count = 0;
            auto it = stringArrays.find(hArray);
            if (it != stringArrays.end()) {
                count = static_cast<int32_t>(it->second.elements.size());
            }
            ctx->followAndSet(countRef, StackEntry(ValueType::Int, count));
            break;
        }
        case 0x91: {  // StrArrayDelete(in: int hStrArray)
            auto hArray = ctx->popInt();
            stringArrays.erase(hArray);
            break;
        }

        // ================================================================
        // SPS (PLC) stubs (not implemented)
        // ================================================================
        case 0x92:  // SPSInit
            qDebug() << "[SPS][STUB] SPSInit - not implemented";
            break;
        case 0x93:  // SPSEnd
            qDebug() << "[SPS][STUB] SPSEnd - not implemented";
            break;
        case 0x94: {  // SPSLeseVonSPS
            qDebug() << "[SPS][STUB] SPSLeseVonSPS - not implemented";
            break;
        }
        case 0x95:  // SPSSendeAnSPS
            qDebug() << "[SPS][STUB] SPSSendeAnSPS - not implemented";
            break;
        case 0x96:  // SPSLeseVakWerte
            qDebug() << "[SPS][STUB] SPSLeseVakWerte - not implemented";
            break;

        // ================================================================
        // FAB / ELDI stubs (not implemented)
        // ================================================================
        case 0x97: {  // ApiJobFsLesenFAB(out: int rc, in: string sgvar, out: int edifehler, out: string jobstatus, out: int fehler, out: int saetze)
            auto saetzeRef = ctx->pop();     // out: int saetze
            auto fehlerRef = ctx->pop();     // out: int fehler
            auto jobstatusRef = ctx->pop();  // out: string jobstatus
            auto edifehlerRef = ctx->pop();  // out: int edifehler
            auto sgvar = ctx->popString();   // in: string sgvar
            auto rcRef = ctx->pop();         // out: int rc
            qDebug().noquote() << "[FAB][STUB] ApiJobFsLesenFAB(sgvar=" << QString::fromStdString(sgvar) << ") -> error (not implemented)";
            ctx->followAndSet(rcRef, StackEntry(ValueType::Int, static_cast<int32_t>(-1)));
            ctx->followAndSet(edifehlerRef, StackEntry(ValueType::Int, static_cast<int32_t>(-1)));
            ctx->followAndSet(jobstatusRef, StackEntry(ValueType::String, std::string("ERROR")));
            ctx->followAndSet(fehlerRef, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            ctx->followAndSet(saetzeRef, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            break;
        }
        case 0x98: {  // ApiResultFsLesenFAB(out: int rc, out: int ausgeblendet, in: int satz)
            auto satz = ctx->popInt();         // in: int satz
            auto ausgeblendetRef = ctx->pop(); // out: int ausgeblendet
            auto rcRef = ctx->pop();           // out: int rc
            qDebug() << "[FAB][STUB] ApiResultFsLesenFAB(satz=" << satz << ") -> error (not implemented)";
            ctx->followAndSet(rcRef, StackEntry(ValueType::Int, static_cast<int32_t>(-1)));
            ctx->followAndSet(ausgeblendetRef, StackEntry(ValueType::Int, static_cast<int32_t>(0)));
            break;
        }
        case 0x99: {  // ELDIOpenStartDialog(in: string CommandParameter, out: int ResultCode)
            auto resultRef = ctx->pop();       // out: int ResultCode
            auto cmdParam = ctx->popString();  // in: string CommandParameter
            qDebug().noquote() << "[ELDI][STUB] ELDIOpenStartDialog(cmd=" << QString::fromStdString(cmdParam) << ") -> error (not implemented)";
            ctx->followAndSet(resultRef, StackEntry(ValueType::Int, static_cast<int32_t>(-1)));
            break;
        }

        // ================================================================
        // Structure / Binary data - REAL implementation
        // ================================================================
        case 0x9a: {  // CreateStructure(out: long handle, in: int length)
            auto length = ctx->popInt();
            auto handleRef = ctx->pop();  // out ref
            int32_t handle = createStructure(length);
            qDebug() << "  CreateStructure length=" << length << "handle=" << handle;
            ctx->followAndSet(handleRef, StackEntry(ValueType::Long, handle));
            break;
        }
        case 0x9b: {  // SetStructureMode(in: int ReadWrite)
            auto readWrite = ctx->popInt();
            currentStructureMode = readWrite;
            qDebug() << "  SetStructureMode mode=" << readWrite;
            break;
        }
        case 0x9c: {  // StructureByte(in: long handle, in: int Offset, inout: byte value)
            auto valueRef = ctx->pop();   // inout ref
            auto offset = ctx->popInt();
            auto handle = ctx->popInt();
            if (currentStructureMode == 0) {
                // Write to buffer: read value from variable, store in buffer
                auto val = ctx->followRef(valueRef);
                writeStructureByte(handle, offset, static_cast<uint8_t>(val.asInt()));
                qDebug() << "  StructureByte WRITE handle=" << handle << "offset=" << offset << "val=" << val.asInt();
            } else {
                // Read from buffer: read from buffer, write to variable
                uint8_t val = readStructureByte(handle, offset);
                ctx->followAndSet(valueRef, StackEntry(ValueType::Byte, static_cast<int32_t>(val)));
                qDebug() << "  StructureByte READ handle=" << handle << "offset=" << offset << "val=" << val;
            }
            break;
        }
        case 0x9d: {  // StructureInt(in: long handle, in: int Offset, inout: int value)
            auto valueRef = ctx->pop();   // inout ref
            auto offset = ctx->popInt();
            auto handle = ctx->popInt();
            if (currentStructureMode == 0) {
                auto val = ctx->followRef(valueRef);
                writeStructureInt(handle, offset, static_cast<int16_t>(val.asInt()));
                qDebug() << "  StructureInt WRITE handle=" << handle << "offset=" << offset << "val=" << val.asInt();
            } else {
                int16_t val = readStructureInt(handle, offset);
                ctx->followAndSet(valueRef, StackEntry(ValueType::Int, static_cast<int32_t>(val)));
                qDebug() << "  StructureInt READ handle=" << handle << "offset=" << offset << "val=" << val;
            }
            break;
        }
        case 0x9e: {  // StructureLong(in: long handle, in: int Offset, inout: long value)
            auto valueRef = ctx->pop();   // inout ref
            auto offset = ctx->popInt();
            auto handle = ctx->popInt();
            if (currentStructureMode == 0) {
                auto val = ctx->followRef(valueRef);
                writeStructureLong(handle, offset, val.asInt());
                qDebug() << "  StructureLong WRITE handle=" << handle << "offset=" << offset << "val=" << val.asInt();
            } else {
                int32_t val = readStructureLong(handle, offset);
                ctx->followAndSet(valueRef, StackEntry(ValueType::Long, val));
                qDebug() << "  StructureLong READ handle=" << handle << "offset=" << offset << "val=" << val;
            }
            break;
        }
        case 0x9f: {  // StructureString(in: long handle, in: int Offset, in: int length, inout: string value)
            auto valueRef = ctx->pop();   // inout ref
            auto length = ctx->popInt();
            auto offset = ctx->popInt();
            auto handle = ctx->popInt();
            if (currentStructureMode == 0) {
                // Write string into buffer
                auto val = ctx->followRef(valueRef);
                writeStructureString(handle, offset, val.asString());
                qDebug() << "  StructureString WRITE handle=" << handle << "offset=" << offset;
            } else {
                // Read string from buffer
                int readLen = (length > 0) ? length : 256;  // default max read
                std::string val = readStructureString(handle, offset, readLen);
                ctx->followAndSet(valueRef, StackEntry(ValueType::String, val));
                qDebug() << "  StructureString READ handle=" << handle << "offset=" << offset << "val='" << QString::fromStdString(val) << "'";
            }
            break;
        }

        default:
            qDebug() << "  UNHANDLED internal:" << funcId << getSystemFunctionName(funcId);
            break;
    }
}

// ============================================================================
// Screen / Menu / State Machine APIs
// ============================================================================

void VM::setScreen(int screenId, bool cyclic) {
    ui->setScreen(screenId, cyclic);

    auto it = ipo.screens.find(screenId);
    if (it != ipo.screens.end()) {
        // Screen executor will be created by the scheduler
        qDebug() << "Setting screen:" << screenId << "cyclic:" << cyclic;
    }
}

void VM::setMenu(int menuHandle) {
    ui->setMenu(menuHandle);

    auto it = ipo.menus.find(menuHandle);
    if (it != ipo.menus.end()) {
        // Execute menu init function.
        // WARNING: executing synchronously would re-enter the VM and corrupt
        // state.currentBlock / state.ip if we're already inside an execute()
        // loop. We save/restore VM state around the nested call to prevent this.
        if (it->second.func) {
            bool savedRunning = state.running;
            const FunctionBlock* savedBlock = state.currentBlock;
            size_t savedIp = state.ip;
            int savedCondition = state.condition;

            execute(&it->second.func.value(), globalCtx.get());

            state.running = savedRunning;
            state.currentBlock = savedBlock;
            state.ip = savedIp;
            state.condition = savedCondition;
        }
    }
}

void VM::executeMenuItem(const FunctionBlock* itemFunc) {
    if (itemFunc) {
        execute(itemFunc, globalCtx.get());
    }
}

void VM::setStateMachine(int smHandle) {
    (void)smHandle;
    // Stub
}

void VM::setState(const QString& stateName) {
    (void)stateName;
    // Stub
}

void VM::callStateMachine(int smHandle) {
    (void)smHandle;
    // Stub
}

void VM::returnStateMachine() {
    // Stub
}

// ============================================================================
// Structure Memory Management
// ============================================================================

int32_t VM::createStructure(int length) {
    int32_t handle = nextStructureHandle++;
    StructureBuffer buf;
    buf.data.resize(length, 0);
    structures[handle] = std::move(buf);
    return handle;
}

void VM::setStructureMode(int32_t handle, int mode) {
    (void)handle;
    currentStructureMode = mode;
}

uint8_t VM::readStructureByte(int32_t handle, int offset) {
    auto it = structures.find(handle);
    if (it == structures.end()) return 0;
    if (offset < 0 || offset >= static_cast<int>(it->second.data.size())) return 0;
    return it->second.data[offset];
}

void VM::writeStructureByte(int32_t handle, int offset, uint8_t value) {
    auto it = structures.find(handle);
    if (it == structures.end()) return;
    if (offset < 0 || offset >= static_cast<int>(it->second.data.size())) return;
    it->second.data[offset] = value;
}

int16_t VM::readStructureInt(int32_t handle, int offset) {
    auto it = structures.find(handle);
    if (it == structures.end()) return 0;
    if (offset < 0 || offset + 1 >= static_cast<int>(it->second.data.size())) return 0;
    return *reinterpret_cast<int16_t*>(&it->second.data[offset]);
}

void VM::writeStructureInt(int32_t handle, int offset, int16_t value) {
    auto it = structures.find(handle);
    if (it == structures.end()) return;
    if (offset < 0 || offset + 1 >= static_cast<int>(it->second.data.size())) return;
    *reinterpret_cast<int16_t*>(&it->second.data[offset]) = value;
}

int32_t VM::readStructureLong(int32_t handle, int offset) {
    auto it = structures.find(handle);
    if (it == structures.end()) return 0;
    if (offset < 0 || offset + 3 >= static_cast<int>(it->second.data.size())) return 0;
    return *reinterpret_cast<int32_t*>(&it->second.data[offset]);
}

void VM::writeStructureLong(int32_t handle, int offset, int32_t value) {
    auto it = structures.find(handle);
    if (it == structures.end()) return;
    if (offset < 0 || offset + 3 >= static_cast<int>(it->second.data.size())) return;
    *reinterpret_cast<int32_t*>(&it->second.data[offset]) = value;
}

std::string VM::readStructureString(int32_t handle, int offset, int length) {
    auto it = structures.find(handle);
    if (it == structures.end()) return "";
    if (offset < 0 || offset >= static_cast<int>(it->second.data.size())) return "";
    int avail = static_cast<int>(it->second.data.size()) - offset;
    if (length > avail) length = avail;
    // Find null terminator or use length
    for (int i = 0; i < length; i++) {
        if (it->second.data[offset + i] == 0) {
            length = i;
            break;
        }
    }
    return std::string(reinterpret_cast<const char*>(&it->second.data[offset]), length);
}

void VM::writeStructureString(int32_t handle, int offset, const std::string& value) {
    auto it = structures.find(handle);
    if (it == structures.end()) return;
    if (offset < 0 || offset >= static_cast<int>(it->second.data.size())) return;
    int avail = static_cast<int>(it->second.data.size()) - offset;
    int len = static_cast<int>(value.length());
    if (len > avail) len = avail;
    std::memcpy(&it->second.data[offset], value.c_str(), len);
    // Null terminate if there's room
    if (len < avail) {
        it->second.data[offset + len] = 0;
    }
}

// ============================================================================
// Input Dialog Helpers
// ============================================================================

QWidget* getDialogParent(QWidget* parent) {
    return parent ? parent : QApplication::activeWindow();
}

void VM::showInputDialogText(ExecutionContext* ctx) {
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef = ctx->pop();

    bool ok;
    QString result = QInputDialog::getText(
        getDialogParent(parentWidget),
        QString::fromStdString(boxTitle),
        QString::fromStdString(boxText),
        QLineEdit::Normal,
        QString(),
        &ok);

    if (ok) {
        ctx->followAndSet(outRef, StackEntry(ValueType::String, result.toStdString()));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showInputDialogNum(ExecutionContext* ctx) {
    auto maxVal = ctx->popReal();
    auto minVal = ctx->popReal();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef = ctx->pop();

    bool ok;
    double result = QInputDialog::getDouble(
        getDialogParent(parentWidget),
        QString::fromStdString(boxTitle),
        QString::fromStdString(boxText),
        0.0, minVal, maxVal, 2, &ok);

    if (ok) {
        ctx->followAndSet(outRef, StackEntry(ValueType::Real, result));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showInputDialogHex(ExecutionContext* ctx) {
    auto maxHex = ctx->popString();
    auto minHex = ctx->popString();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef = ctx->pop();

    bool ok;
    QString result = QInputDialog::getText(
        getDialogParent(parentWidget),
        QString::fromStdString(boxTitle),
        QString::fromStdString(boxText) + QString(" (").arg(QString::fromStdString(minHex)) + " - " + QString::fromStdString(maxHex) + ")",
        QLineEdit::Normal,
        QString::fromStdString(minHex),
        &ok);

    if (ok && !result.isEmpty()) {
        ctx->followAndSet(outRef, StackEntry(ValueType::String, result.toStdString()));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showInputDialogDigital(ExecutionContext* ctx) {
    auto trueText = ctx->popString();
    auto falseText = ctx->popString();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef = ctx->pop();

    QStringList items;
    items << QString::fromStdString(falseText);
    items << QString::fromStdString(trueText);

    bool ok;
    QString result = QInputDialog::getItem(
        getDialogParent(parentWidget),
        QString::fromStdString(boxTitle),
        QString::fromStdString(boxText),
        items,
        0,  // default to falseText
        false, &ok);

    if (ok) {
        bool val = (result == QString::fromStdString(trueText));
        ctx->followAndSet(outRef, StackEntry(ValueType::Bool, val));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showInputDialog2Text(ExecutionContext* ctx) {
    auto boxStr2 = ctx->popString();
    auto boxStr1 = ctx->popString();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef2 = ctx->pop();
    auto outRef1 = ctx->pop();

    QDialog dialog(getDialogParent(parentWidget));
    dialog.setWindowTitle(QString::fromStdString(boxTitle));

    QFormLayout form(&dialog);
    form.addRow(new QLabel(QString::fromStdString(boxText)));

    QLineEdit* line1 = new QLineEdit(&dialog);
    QLineEdit* line2 = new QLineEdit(&dialog);
    form.addRow(QString::fromStdString(boxStr1), line1);
    form.addRow(QString::fromStdString(boxStr2), line2);

    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
    form.addRow(&buttons);

    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        ctx->followAndSet(outRef1, StackEntry(ValueType::String, line1->text().toStdString()));
        ctx->followAndSet(outRef2, StackEntry(ValueType::String, line2->text().toStdString()));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showInputDialog2HexNum(ExecutionContext* ctx) {
    auto maxNum = ctx->popInt();
    auto minNum = ctx->popInt();
    auto maxHex = ctx->popString();
    auto minHex = ctx->popString();
    auto boxStr2 = ctx->popString();
    auto boxStr1 = ctx->popString();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outNumRef = ctx->pop();
    auto outHexRef = ctx->pop();

    QDialog dialog(getDialogParent(parentWidget));
    dialog.setWindowTitle(QString::fromStdString(boxTitle));

    QFormLayout form(&dialog);
    form.addRow(new QLabel(QString::fromStdString(boxText)));

    QLineEdit* hexLine = new QLineEdit(&dialog);
    QLineEdit* numLine = new QLineEdit(&dialog);
    form.addRow(QString::fromStdString(boxStr1), hexLine);
    form.addRow(QString::fromStdString(boxStr2), numLine);

    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
    form.addRow(&buttons);

    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        ctx->followAndSet(outHexRef, StackEntry(ValueType::String, hexLine->text().toStdString()));
        bool numOk;
        int numVal = numLine->text().toInt(&numOk);
        ctx->followAndSet(outNumRef, StackEntry(ValueType::Int, numOk ? numVal : 0));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showInputDialog2Hex(ExecutionContext* ctx) {
    auto maxHex2 = ctx->popString();
    auto minHex2 = ctx->popString();
    auto maxHex1 = ctx->popString();
    auto minHex1 = ctx->popString();
    auto boxStr2 = ctx->popString();
    auto boxStr1 = ctx->popString();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef2 = ctx->pop();
    auto outRef1 = ctx->pop();

    QDialog dialog(getDialogParent(parentWidget));
    dialog.setWindowTitle(QString::fromStdString(boxTitle));

    QFormLayout form(&dialog);
    form.addRow(new QLabel(QString::fromStdString(boxText)));

    QLineEdit* line1 = new QLineEdit(&dialog);
    QLineEdit* line2 = new QLineEdit(&dialog);
    form.addRow(QString::fromStdString(boxStr1), line1);
    form.addRow(QString::fromStdString(boxStr2), line2);

    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
    form.addRow(&buttons);

    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        ctx->followAndSet(outRef1, StackEntry(ValueType::String, line1->text().toStdString()));
        ctx->followAndSet(outRef2, StackEntry(ValueType::String, line2->text().toStdString()));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showInputDialog2Int(ExecutionContext* ctx) {
    auto max2 = ctx->popInt();
    auto min2 = ctx->popInt();
    auto max1 = ctx->popInt();
    auto min1 = ctx->popInt();
    auto boxStr2 = ctx->popString();
    auto boxStr1 = ctx->popString();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef2 = ctx->pop();
    auto outRef1 = ctx->pop();

    QDialog dialog(getDialogParent(parentWidget));
    dialog.setWindowTitle(QString::fromStdString(boxTitle));

    QFormLayout form(&dialog);
    form.addRow(new QLabel(QString::fromStdString(boxText)));

    QLineEdit* line1 = new QLineEdit(&dialog);
    QLineEdit* line2 = new QLineEdit(&dialog);
    form.addRow(QString::fromStdString(boxStr1), line1);
    form.addRow(QString::fromStdString(boxStr2), line2);

    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
    form.addRow(&buttons);

    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        bool ok1, ok2;
        int val1 = line1->text().toInt(&ok1);
        int val2 = line2->text().toInt(&ok2);
        ctx->followAndSet(outRef1, StackEntry(ValueType::Int, ok1 ? val1 : 0));
        ctx->followAndSet(outRef2, StackEntry(ValueType::Int, ok2 ? val2 : 0));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showSimNum(ExecutionContext* ctx) {
    // Simulation function - same as inputnum but shows "SIM" in title
    auto maxVal = ctx->popReal();
    auto minVal = ctx->popReal();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef = ctx->pop();

    bool ok;
    double result = QInputDialog::getDouble(
        getDialogParent(parentWidget),
        "SIM: " + QString::fromStdString(boxTitle),
        QString::fromStdString(boxText),
        minVal, minVal, maxVal, 2, &ok);

    if (ok) {
        ctx->followAndSet(outRef, StackEntry(ValueType::Real, result));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

void VM::showSimDigital(ExecutionContext* ctx) {
    // Simulation function - same as inputdigital but shows "SIM" in title
    auto trueText = ctx->popString();
    auto falseText = ctx->popString();
    auto boxText = ctx->popString();
    auto boxTitle = ctx->popString();
    auto outRef = ctx->pop();

    QStringList items;
    items << QString::fromStdString(falseText);
    items << QString::fromStdString(trueText);

    bool ok;
    QString result = QInputDialog::getItem(
        getDialogParent(parentWidget),
        "SIM: " + QString::fromStdString(boxTitle),
        QString::fromStdString(boxText),
        items,
        0, false, &ok);

    if (ok) {
        bool val = (result == QString::fromStdString(trueText));
        ctx->followAndSet(outRef, StackEntry(ValueType::Bool, val));
        lastInputState = 0;
    } else {
        lastInputState = 1;
    }
}

} // namespace Inpa
