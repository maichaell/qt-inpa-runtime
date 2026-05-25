#include "ipo_dumper.h"
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <set>
#include <map>
#include <functional>
#include <cstdio>

namespace Inpa {

IpoDumper::IpoDumper(const IpoFile& ipo, DumpOptions opts)
    : ipo(ipo), options(opts) {}

std::string IpoDumper::dump() const {
    std::ostringstream out;
    dump(out);
    return out.str();
}

void IpoDumper::dump(std::ostream& out) const {
    if (options.sourceLevel) {
        sourceFile(out);
    } else if (options.decompile) {
        decompileFile(out);
    } else {
        dumpHeader(out);
        dumpFunctions(out);
        dumpScreens(out);
        dumpMenus(out);
        dumpStateMachines(out);
    }
}

std::string IpoDumper::dumpFunction(const FunctionBlock& func) const {
    std::ostringstream out;
    dumpFunctionBlock(out, func);
    return out.str();
}

// ============================================================================
// Header
// ============================================================================

void IpoDumper::dumpHeader(std::ostream& out) const {
    out << "; IPO Disassembly\n";
    out << "; Version: " << (int)ipo.header.versionHi << "."
        << (int)ipo.header.versionLo << "\n";
    out << "\n";
    out << "; Globals: " << ipo.globals.types.size() << "\n";
    out << "; Constants: " << ipo.constants.values.size() << "\n";
    out << "; Functions: " << ipo.functions.size() << "\n";
    out << "; Screens: " << ipo.screens.size() << "\n";
    out << "; Menus: " << ipo.menus.size() << "\n";
    out << "; State Machines: " << ipo.stateMachines.size() << "\n";
    out << "\n";
}

// ============================================================================
// Functions
// ============================================================================

void IpoDumper::dumpFunctions(std::ostream& out) const {
    if (ipo.functions.empty()) return;
    out << "; ======== FUNCTIONS ========\n\n";

    for (const auto& [id, func] : ipo.functions) {
        out << "; ========================================\n";
        out << "; Function: " << func.header.name << "\n";
        out << "; Block ID: " << func.header.blockId << "\n";
        out << "; Instructions: " << func.instructions.size() << "\n";
        out << "; ========================================\n";
        dumpInstructions(out, func.instructions);
        out << "\n";
    }
}

// ============================================================================
// Screens
// ============================================================================

void IpoDumper::dumpScreens(std::ostream& out) const {
    if (ipo.screens.empty()) return;
    out << "; ======== SCREENS ========\n\n";

    for (const auto& [id, screen] : ipo.screens) {
        out << "; ----------------------------------------\n";
        out << "; Screen: " << screen.header.name << "\n";
        out << "; Block ID: " << screen.header.blockId << "\n";
        out << "; Lines: " << screen.lines.size() << "\n";
        out << "; ----------------------------------------\n";

        if (screen.allocFunc && !screen.allocFunc->instructions.empty()) {
            out << "\n; [ALLOC]\n";
            dumpInstructions(out, screen.allocFunc->instructions);
        }

        if (screen.initFunc && !screen.initFunc->instructions.empty()) {
            out << "\n; [INIT]\n";
            dumpInstructions(out, screen.initFunc->instructions);
        }

        for (size_t i = 0; i < screen.lines.size(); ++i) {
            const auto& line = screen.lines[i];
            out << "\n; [LINE " << i << "] " << line.header.name << "\n";
            if (line.func) {
                dumpInstructions(out, line.func->instructions);
            }

            for (size_t j = 0; j < line.controls.size(); ++j) {
                const auto& ctrl = line.controls[j];
                out << "\n; [LINE " << i << "][CTRL " << j << "] "
                    << ctrl.header.name << "\n";
                if (ctrl.func) {
                    dumpInstructions(out, ctrl.func->instructions);
                }
            }
        }
        out << "\n";
    }
}

// ============================================================================
// Menus
// ============================================================================

void IpoDumper::dumpMenus(std::ostream& out) const {
    if (ipo.menus.empty()) return;
    out << "; ======== MENUS ========\n\n";

    for (const auto& [id, menu] : ipo.menus) {
        out << "; ----------------------------------------\n";
        out << "; Menu: " << menu.header.name << "\n";
        out << "; Block ID: " << menu.header.blockId << "\n";
        out << "; Items: " << menu.items.size() << "\n";
        out << "; ----------------------------------------\n";

        if (menu.func && !menu.func->instructions.empty()) {
            out << "\n; [INIT]\n";
            dumpInstructions(out, menu.func->instructions);
        }

        for (size_t i = 0; i < menu.items.size(); ++i) {
            const auto& item = menu.items[i];
            out << "\n; [ITEM " << i << "] " << item.header.name << "\n";
            if (item.func) {
                dumpInstructions(out, item.func->instructions);
            }
        }
        out << "\n";
    }
}

// ============================================================================
// State Machines
// ============================================================================

void IpoDumper::dumpStateMachines(std::ostream& out) const {
    if (ipo.stateMachines.empty()) return;
    out << "; ======== STATE MACHINES ========\n\n";

    for (const auto& [id, sm] : ipo.stateMachines) {
        out << "; ----------------------------------------\n";
        out << "; State Machine: " << sm.header.name << "\n";
        out << "; Block ID: " << sm.header.blockId << "\n";
        out << "; States: " << sm.states.size() << "\n";
        out << "; ----------------------------------------\n";

        if (sm.func && !sm.func->instructions.empty()) {
            out << "\n; [INIT]\n";
            dumpInstructions(out, sm.func->instructions);
        }

        for (size_t i = 0; i < sm.states.size(); ++i) {
            const auto& state = sm.states[i];
            out << "\n; [STATE] " << state.header.name << "\n";
            if (state.func) {
                dumpInstructions(out, state.func->instructions);
            }
        }
        out << "\n";
    }
}

// ============================================================================
// Instruction Disassembly
// ============================================================================

void IpoDumper::dumpFunctionBlock(std::ostream& out, const FunctionBlock& func,
                                  const std::string& label) const {
    if (!label.empty()) {
        out << "; " << label << "\n";
    }
    out << "; Function: " << func.header.name << "\n";
    out << "; Block ID: " << func.header.blockId << "\n";
    out << "; Instructions: " << func.instructions.size() << "\n";
    dumpInstructions(out, func.instructions);
}

void IpoDumper::dumpInstructions(std::ostream& out,
                                 const std::vector<Instruction>& instrs) const {
    // Pre-scan for jump targets (for label resolution)
    std::set<uint16_t> jumpTargets;
    if (options.resolveLabels) {
        for (const auto& instr : instrs) {
            if (instr.opcode == static_cast<uint8_t>(Opcode::JMP) ||
                instr.opcode == static_cast<uint8_t>(Opcode::JMPNZ)) {
                jumpTargets.insert(instr.operand2);
            }
        }
    }

    for (size_t i = 0; i < instrs.size(); ++i) {
        const auto& instr = instrs[i];

        // Emit label if this is a jump target
        if (options.resolveLabels && jumpTargets.count(static_cast<uint16_t>(i))) {
            out << "L" << i << ":\n";
        }

        std::ostringstream line;

        // Address
        if (options.showAddress) {
            line << "  " << std::setfill('0') << std::setw(4) << std::hex << i
                 << std::dec << ": ";
        } else {
            line << "  ";
        }

        // Raw bytes (little-endian representation of the 32-bit raw word)
        if (options.showRaw) {
            uint32_t raw = instr.raw;
            line << "[" << std::hex << std::setfill('0')
                 << std::setw(2) << (raw & 0xFF) << " "
                 << std::setw(2) << ((raw >> 8) & 0xFF) << " "
                 << std::setw(2) << ((raw >> 16) & 0xFF) << " "
                 << std::setw(2) << ((raw >> 24) & 0xFF) << "] "
                 << std::dec;
        }

        // Mnemonic (pad to 13 chars with spaces)
        std::string mnemonic = formatOpcode(instr.opcode);
        mnemonic.resize(13, ' ');
        line << mnemonic;

        // Operands + comments
        std::string operands;
        std::string comment;

        auto opcode = static_cast<Opcode>(instr.opcode);
        switch (opcode) {
            case Opcode::LOAD:
            case Opcode::PUSHREF:
            case Opcode::LOADINOUTREF:
            case Opcode::PUSHR:
            case Opcode::PUSHREFSTORE: {
                std::string scope = formatScope(instr.operand1);
                operands = scope + "[" + std::to_string(instr.operand2) + "]";
                // Annotate constants
                if (instr.operand1 == static_cast<uint8_t>(Scope::Const)) {
                    operands += " " + formatConstant(instr.operand2);
                }
                break;
            }
            case Opcode::NOP:
                break;
            case Opcode::MOVE:
                comment = "assign";
                break;
            case Opcode::ALLOC:
                operands = std::to_string(instr.operand2);
                comment = "allocate locals";
                break;
            case Opcode::ALU:
                operands = formatAluOp(instr.operand1);
                break;
            case Opcode::JMP:
                if (options.resolveLabels) {
                    operands = "@L" + std::to_string(instr.operand2);
                } else {
                    operands = "@" + std::to_string(instr.operand2);
                }
                break;
            case Opcode::JMPNZ:
                if (options.resolveLabels) {
                    operands = "@L" + std::to_string(instr.operand2);
                } else {
                    operands = "@" + std::to_string(instr.operand2);
                }
                comment = "jump if false";
                break;
            case Opcode::CALL:
                operands = formatCallTarget(instr.operand1, instr.operand2);
                break;
            case Opcode::CALLE: {
                // DLL call — operand2 is constant index with the DLL string
                operands = "dll[" + std::to_string(instr.operand2) + "]";
                if (instr.operand2 < ipo.constants.values.size()) {
                    const auto& c = ipo.constants.values[instr.operand2];
                    if (c.type == ValueType::String) {
                        operands += " ; \"" + c.asString() + "\"";
                    }
                }
                break;
            }
            case Opcode::RET:
                comment = "return";
                break;
            case Opcode::FRAME:
                comment = "push call frame";
                break;
            case Opcode::LOGTABLE:
                operands = "table[" + std::to_string(instr.operand2) + "]";
                comment = "logic table lookup";
                break;
            case Opcode::PUSHIMM: {
                // Inline immediates vs constant pool reference
                switch (instr.operand1) {
                    case 0x50:  // Bool
                        operands = std::to_string(instr.operand2);
                        comment = "bool " + std::string(instr.operand2 ? "TRUE" : "FALSE");
                        break;
                    case 0x51:  // Int
                        operands = std::to_string(static_cast<int16_t>(instr.operand2));
                        comment = "int";
                        break;
                    case 0x52:  // Byte
                        operands = std::to_string(instr.operand2 & 0xFF);
                        comment = "byte";
                        break;
                    case 0x53: { // Long (sign-extend 16-bit operand to 32)
                        int32_t longVal = static_cast<int16_t>(instr.operand2);
                        operands = std::to_string(longVal);
                        comment = "long";
                        break;
                    }
                    default:
                        // Constant pool reference
                        operands = "const[" + std::to_string(instr.operand2) + "]";
                        operands += " " + formatConstant(instr.operand2);
                        break;
                }
                break;
            }
            default: {
                // Unknown opcode
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%02x, %04x", instr.operand1, instr.operand2);
                operands = buf;
                break;
            }
        }

        line << operands;

        if (options.showComments && !comment.empty()) {
            line << " ; " << comment;
        }

        out << line.str() << "\n";
    }
}

// ============================================================================
// Formatting Helpers
// ============================================================================

std::string IpoDumper::formatOpcode(uint8_t opcode) {
    switch (static_cast<Opcode>(opcode)) {
        case Opcode::LOAD:         return "LOAD";
        case Opcode::PUSHREF:      return "PUSHREF";
        case Opcode::LOADINOUTREF: return "LOADINOUTREF";
        case Opcode::NOP:          return "NOP";
        case Opcode::MOVE:         return "MOVE";
        case Opcode::PUSHR:        return "PUSHR";
        case Opcode::PUSHREFSTORE: return "PUSHREFSTORE";
        case Opcode::ALLOC:        return "ALLOC";
        case Opcode::ALU:          return "ALU";
        case Opcode::JMP:          return "JMP";
        case Opcode::JMPNZ:       return "JMPNZ";
        case Opcode::CALL:         return "CALL";
        case Opcode::CALLE:        return "CALLE";
        case Opcode::RET:          return "RET";
        case Opcode::FRAME:        return "FRAME";
        case Opcode::LOGTABLE:     return "LOGTABLE";
        case Opcode::PUSHIMM:      return "PUSHIMM";
        default: {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "OP_%02X", opcode);
            return buf;
        }
    }
}

std::string IpoDumper::formatAluOp(uint8_t op) {
    switch (static_cast<AluOp>(op)) {
        case AluOp::ADD:  return "ADD";
        case AluOp::SUB:  return "SUB";
        case AluOp::MUL:  return "MUL";
        case AluOp::DIV:  return "DIV";
        case AluOp::LT:   return "LT";
        case AluOp::GT:   return "GT";
        case AluOp::LE:   return "LE";
        case AluOp::GE:   return "GE";
        case AluOp::EQ:   return "EQ";
        case AluOp::NE:   return "NE";
        case AluOp::AND:  return "AND";
        case AluOp::OR:   return "OR";
        case AluOp::XOR:  return "XOR";
        case AluOp::NEG:  return "NEG";
        case AluOp::NOT:  return "NOT";
        case AluOp::BAND: return "BAND";
        case AluOp::BOR:  return "BOR";
        case AluOp::BXOR: return "BXOR";
        default: {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "ALU_%02X", op);
            return buf;
        }
    }
}

std::string IpoDumper::formatScope(uint8_t scope) {
    switch (static_cast<Scope>(scope)) {
        case Scope::Global:       return "global";
        case Scope::Const:        return "const";
        case Scope::Local:        return "local";
        case Scope::Screen:       return "screen";
        case Scope::Menu:         return "menu";
        case Scope::StateMachine: return "state";
        default: {
            char buf[16];
            if (scope >= 0x40) {
                std::snprintf(buf, sizeof(buf), "ui_%02x", scope);
            } else {
                std::snprintf(buf, sizeof(buf), "scope_%02x", scope);
            }
            return buf;
        }
    }
}

std::string IpoDumper::formatValueType(ValueType type) {
    switch (type) {
        case ValueType::Void:    return "void";
        case ValueType::Bool:    return "bool";
        case ValueType::Byte:    return "byte";
        case ValueType::Int:     return "int";
        case ValueType::Long:    return "long";
        case ValueType::Real:    return "real";
        case ValueType::String:  return "string";
        case ValueType::ULong:   return "ulong";
        case ValueType::Numeric: return "numeric";
        case ValueType::Object:  return "object";
        default:                 return "unknown";
    }
}

std::string IpoDumper::formatConstant(uint16_t index) const {
    if (index >= ipo.constants.values.size()) {
        return "";
    }
    const auto& c = ipo.constants.values[index];
    std::string result = "; " + formatValueType(c.type) + " ";

    switch (c.type) {
        case ValueType::String: {
            std::string s = c.asString();
            // Escape special chars and truncate
            std::string escaped;
            for (size_t i = 0; i < s.size() && i < 40; ++i) {
                if (s[i] == '\n') escaped += "\\n";
                else if (s[i] == '\r') escaped += "\\r";
                else if (s[i] == '\t') escaped += "\\t";
                else if (s[i] == '"') escaped += "\\\"";
                else escaped += s[i];
            }
            if (s.size() > 40) escaped += "...";
            result += "\"" + escaped + "\"";
            break;
        }
        case ValueType::Bool:
            result += (c.asBool() ? "TRUE" : "FALSE");
            break;
        case ValueType::Int:
        case ValueType::Long:
        case ValueType::Byte:
            result += std::to_string(c.asInt());
            break;
        case ValueType::Real:
            result += std::to_string(c.asReal());
            break;
        default:
            result += "?";
            break;
    }
    return result;
}

std::string IpoDumper::formatCallTarget(uint8_t op1, uint16_t op2) const {
    if (op1 == static_cast<uint8_t>(CallTarget::SystemFunction)) {
        // System function call
        const char* name = getSystemFunctionName(static_cast<uint8_t>(op2));
        if (name) {
            return std::string("sys ") + name;
        }
        char buf[16];
        std::snprintf(buf, sizeof(buf), "sys_%02x", op2);
        return buf;
    } else if (op1 == static_cast<uint8_t>(CallTarget::UserFunction)) {
        // User function call — resolve name from functions map
        auto it = ipo.functions.find(op2);
        if (it != ipo.functions.end()) {
            return "user " + it->second.header.name;
        }
        return "func_" + std::to_string(op2);
    }
    // Unknown call target type
    char buf[32];
    std::snprintf(buf, sizeof(buf), "call_%02x[%d]", op1, op2);
    return buf;
}

// ============================================================================
// Decompiled Mode — Higher-level pseudo-source output
// ============================================================================

void IpoDumper::decompileFile(std::ostream& out) const {
    out << "// Input: IPO format " << (int)ipo.header.versionHi << "."
        << (int)ipo.header.versionLo << "\n";
    out << "\n";
    decompileGlobals(out);
    decompileFunctions(out);
    decompileScreens(out);
    decompileMenus(out);
    decompileStateMachines(out);
}

void IpoDumper::decompileGlobals(std::ostream& out) const {
    if (ipo.globals.types.empty()) return;
    out << "// Globals\n";
    for (size_t i = 1; i < ipo.globals.types.size(); ++i) {
        char idx[16];
        std::snprintf(idx, sizeof(idx), "%04X", static_cast<unsigned>(i));
        out << formatValueType(ipo.globals.types[i]) << " var_" << idx << ";\n";
    }
    out << "\n";
}

void IpoDumper::decompileFunctions(std::ostream& out) const {
    for (const auto& [id, func] : ipo.functions) {
        char idHex[16];
        std::snprintf(idHex, sizeof(idHex), "0x%02X", id);
        out << "// Function Index: " << idHex << "\n";
        out << func.header.name << " {\n";
        decompileInstructions(out, func.instructions, "    ");
        out << "}\n\n";
    }
}

void IpoDumper::decompileScreens(std::ostream& out) const {
    for (const auto& [id, screen] : ipo.screens) {
        char idHex[16];
        std::snprintf(idHex, sizeof(idHex), "0x%02X", id);
        out << "// Screen Index: " << idHex << "\n";
        out << "SCREEN " << screen.header.name << " () {\n";

        // Alloc block → "// Local context"
        if (screen.allocFunc && !screen.allocFunc->instructions.empty()) {
            out << "    // Local context\n";
            decompileInstructions(out, screen.allocFunc->instructions, "    ");
            out << "\n";
        }

        // Init block → "// Ops Context"
        if (screen.initFunc && !screen.initFunc->instructions.empty()) {
            out << "    // Ops Context\n";
            decompileInstructions(out, screen.initFunc->instructions, "    ");
        }

        // LINE blocks
        for (size_t i = 0; i < screen.lines.size(); ++i) {
            const auto& line = screen.lines[i];
            out << "\n    LINE (\"" << line.header.arg1 << "\", \""
                << line.header.arg2 << "\") {\n";
            if (line.func) {
                decompileInstructions(out, line.func->instructions, "        ");
            }

            for (size_t j = 0; j < line.controls.size(); ++j) {
                const auto& ctrl = line.controls[j];
                out << "\n        CTRL {\n";
                if (ctrl.func) {
                    decompileInstructions(out, ctrl.func->instructions, "            ");
                }
                out << "        }\n";
            }
            out << "    }\n";
        }

        out << "}\n\n";
    }
}

void IpoDumper::decompileMenus(std::ostream& out) const {
    for (const auto& [id, menu] : ipo.menus) {
        char idHex[16];
        std::snprintf(idHex, sizeof(idHex), "0x%02X", id);
        out << "// Menu Index: " << idHex << "\n";
        out << "MENU " << menu.header.name << " () {\n";

        // Init block
        if (menu.func && !menu.func->instructions.empty()) {
            out << "    INIT {\n";
            decompileInstructions(out, menu.func->instructions, "        ");
            out << "    }\n";
        }

        // Menu items — F-key number in header.flags, label in header.arg1
        for (size_t i = 0; i < menu.items.size(); ++i) {
            const auto& item = menu.items[i];
            out << "\n    ITEM(" << item.header.flags
                << ", \"" << item.header.arg1 << "\") {\n";
            if (item.func) {
                decompileInstructions(out, item.func->instructions, "        ");
            }
            out << "    }\n";
        }

        out << "}\n\n";
    }
}

void IpoDumper::decompileStateMachines(std::ostream& out) const {
    for (const auto& [id, sm] : ipo.stateMachines) {
        char idHex[16];
        std::snprintf(idHex, sizeof(idHex), "0x%02X", id);
        out << "// StateMachine Index: " << idHex << "\n";
        out << "STATEMACHINE " << sm.header.name << " () {\n";

        if (sm.func && !sm.func->instructions.empty()) {
            out << "    INIT {\n";
            decompileInstructions(out, sm.func->instructions, "        ");
            out << "    }\n";
        }

        for (size_t i = 0; i < sm.states.size(); ++i) {
            const auto& state = sm.states[i];
            out << "\n    STATE \"" << state.header.name << "\" {\n";
            if (state.func) {
                decompileInstructions(out, state.func->instructions, "        ");
            }
            out << "    }\n";
        }

        out << "}\n\n";
    }
}

void IpoDumper::decompileInstructions(std::ostream& out,
                                       const std::vector<Instruction>& instrs,
                                       const std::string& indent) const {
    for (size_t i = 0; i < instrs.size(); ++i) {
        // Address (uppercase hex, variable width)
        char addr[16];
        if (instrs.size() > 0x100) {
            std::snprintf(addr, sizeof(addr), "%04X", static_cast<unsigned>(i));
        } else {
            std::snprintf(addr, sizeof(addr), "%02X", static_cast<unsigned>(i));
        }
        out << indent << addr << ": " << decompileInstruction(instrs[i]) << "\n";
    }
}

std::string IpoDumper::decompileInstruction(const Instruction& instr) const {
    auto opcode = static_cast<Opcode>(instr.opcode);
    char buf[256];

    switch (opcode) {
        case Opcode::LOAD: {
            auto scope = static_cast<Scope>(instr.operand1);
            switch (scope) {
                case Scope::Const:
                    return "pushconst(" + formatConstantValue(instr.operand2) + ")";
                case Scope::Global:
                    std::snprintf(buf, sizeof(buf), "pushglobal(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Local:
                    std::snprintf(buf, sizeof(buf), "pushlocal(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Screen:
                    std::snprintf(buf, sizeof(buf), "pushscreen(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Menu:
                    std::snprintf(buf, sizeof(buf), "pushmenu(0x%02X)", instr.operand2);
                    return buf;
                case Scope::StateMachine:
                    std::snprintf(buf, sizeof(buf), "pushstate(0x%02X)", instr.operand2);
                    return buf;
                default:
                    std::snprintf(buf, sizeof(buf), "push_%02x(0x%02X)", instr.operand1, instr.operand2);
                    return buf;
            }
        }
        case Opcode::PUSHREF: {
            auto scope = static_cast<Scope>(instr.operand1);
            switch (scope) {
                case Scope::Global:
                    std::snprintf(buf, sizeof(buf), "pushoutvar(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Local:
                    std::snprintf(buf, sizeof(buf), "pushoutvarlocal(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Screen: {
                    std::string name = resolveScreenName(instr.operand2);
                    return "pushoutvarscreen(" + name + ")";
                }
                case Scope::Menu:
                    std::snprintf(buf, sizeof(buf), "pushoutvarmenu(0x%02X)", instr.operand2);
                    return buf;
                case Scope::StateMachine:
                    std::snprintf(buf, sizeof(buf), "pushoutvarstate(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Const:
                    std::snprintf(buf, sizeof(buf), "pushoutconst(0x%02X)", instr.operand2);
                    return buf;
                default:
                    std::snprintf(buf, sizeof(buf), "pushoutvar_%02x(0x%02X)", instr.operand1, instr.operand2);
                    return buf;
            }
        }
        case Opcode::LOADINOUTREF: {
            std::snprintf(buf, sizeof(buf), "pushinoutvar(0x%02X)", instr.operand2);
            return buf;
        }
        case Opcode::PUSHR: {
            auto scope = static_cast<Scope>(instr.operand1);
            switch (scope) {
                case Scope::Global:
                    std::snprintf(buf, sizeof(buf), "storeglobal(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Local:
                    std::snprintf(buf, sizeof(buf), "storelocal(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Screen:
                    std::snprintf(buf, sizeof(buf), "storescreen(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Menu:
                    std::snprintf(buf, sizeof(buf), "storemenu(0x%02X)", instr.operand2);
                    return buf;
                case Scope::StateMachine:
                    std::snprintf(buf, sizeof(buf), "storestate(0x%02X)", instr.operand2);
                    return buf;
                default:
                    std::snprintf(buf, sizeof(buf), "store_%02x(0x%02X)", instr.operand1, instr.operand2);
                    return buf;
            }
        }
        case Opcode::PUSHREFSTORE: {
            auto scope = static_cast<Scope>(instr.operand1);
            switch (scope) {
                case Scope::Global:
                    std::snprintf(buf, sizeof(buf), "storerefglobal(0x%02X)", instr.operand2);
                    return buf;
                case Scope::Local:
                    std::snprintf(buf, sizeof(buf), "storereflocal(0x%02X)", instr.operand2);
                    return buf;
                default:
                    std::snprintf(buf, sizeof(buf), "storeref_%02x(0x%02X)", instr.operand1, instr.operand2);
                    return buf;
            }
        }
        case Opcode::NOP:
            return "nop";
        case Opcode::MOVE:
            return "pop(0x01)";
        case Opcode::ALLOC: {
            // Emit typed local variable declarations
            // The ALLOC operand2 holds a count, but the reference dump shows
            // per-slot localvar{type} entries. We just emit a single alloc.
            std::snprintf(buf, sizeof(buf), "alloc(%d)", instr.operand2);
            return buf;
        }
        case Opcode::ALU:
            return formatAluOpLower(instr.operand1);
        case Opcode::JMP:
            std::snprintf(buf, sizeof(buf), "jmp(0x%X)", instr.operand2);
            return buf;
        case Opcode::JMPNZ:
            // Reference dump uses jz (jump if zero / false) for JMPNZ
            std::snprintf(buf, sizeof(buf), "jz(0x%X)", instr.operand2);
            return buf;
        case Opcode::CALL: {
            if (instr.operand1 == static_cast<uint8_t>(CallTarget::SystemFunction)) {
                const char* name = getSystemFunctionName(static_cast<uint8_t>(instr.operand2));
                if (name) return std::string("callextern(") + name + ")";
                std::snprintf(buf, sizeof(buf), "callextern(sys_0x%02X)", instr.operand2);
                return buf;
            } else if (instr.operand1 == static_cast<uint8_t>(CallTarget::UserFunction)) {
                std::string name = resolveFunctionName(instr.operand2);
                return "calllocal(" + name + ")";
            }
            std::snprintf(buf, sizeof(buf), "call_%02x(0x%02X)", instr.operand1, instr.operand2);
            return buf;
        }
        case Opcode::CALLE: {
            // DLL import call — resolve the constant string for the import signature
            if (instr.operand2 < ipo.constants.values.size()) {
                const auto& c = ipo.constants.values[instr.operand2];
                if (c.type == ValueType::String) {
                    return "callimport( " + c.asString() + " )";
                }
            }
            std::snprintf(buf, sizeof(buf), "callimport(dll[%d])", instr.operand2);
            return buf;
        }
        case Opcode::RET:
            return "return";
        case Opcode::FRAME:
            return "clearstack";
        case Opcode::LOGTABLE:
            std::snprintf(buf, sizeof(buf), "logtable(%d)", instr.operand2);
            return buf;
        case Opcode::PUSHIMM: {
            // Inline immediates
            switch (instr.operand1) {
                case 0x50:  // Bool
                    return std::string("pushconst(") +
                           (instr.operand2 ? "true" : "false") + ")";
                case 0x51: { // Int
                    std::snprintf(buf, sizeof(buf), "pushconst(0x%04X)",
                                  static_cast<uint16_t>(instr.operand2));
                    return buf;
                }
                case 0x52: { // Byte
                    std::snprintf(buf, sizeof(buf), "pushconst(0x%02X)",
                                  instr.operand2 & 0xFF);
                    return buf;
                }
                case 0x53: { // Long (sign-extend 16-bit operand to 32)
                    int32_t longVal = static_cast<int16_t>(instr.operand2);
                    std::snprintf(buf, sizeof(buf), "pushconst(0x%08X)",
                                  static_cast<uint32_t>(longVal));
                    return buf;
                }
                default:
                    // Constant pool reference
                    return "pushconst(" + formatConstantValue(instr.operand2) + ")";
            }
        }
        default: {
            std::snprintf(buf, sizeof(buf), "unknown_%02x(%02x, %04x)",
                          instr.opcode, instr.operand1, instr.operand2);
            return buf;
        }
    }
}

// ============================================================================
// Decompiled-mode formatting helpers
// ============================================================================

std::string IpoDumper::formatAluOpLower(uint8_t op) {
    switch (static_cast<AluOp>(op)) {
        case AluOp::ADD:  return "add";
        case AluOp::SUB:  return "sub";
        case AluOp::MUL:  return "mul";
        case AluOp::DIV:  return "div";
        case AluOp::LT:   return "lt";
        case AluOp::GT:   return "gt";
        case AluOp::LE:   return "le";
        case AluOp::GE:   return "ge";
        case AluOp::EQ:   return "eq";
        case AluOp::NE:   return "ne";
        case AluOp::AND:  return "and";
        case AluOp::OR:   return "or";
        case AluOp::XOR:  return "xor";
        case AluOp::NEG:  return "neg";
        case AluOp::NOT:  return "not";
        case AluOp::BAND: return "band";
        case AluOp::BOR:  return "bor";
        case AluOp::BXOR: return "bxor";
        default: {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "alu_%02x", op);
            return buf;
        }
    }
}

std::string IpoDumper::formatConstantValue(uint16_t index) const {
    if (index >= ipo.constants.values.size()) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "const[%d]", index);
        return buf;
    }
    const auto& c = ipo.constants.values[index];
    char buf[64];
    switch (c.type) {
        case ValueType::String: {
            std::string s = c.asString();
            std::string escaped;
            for (size_t i = 0; i < s.size(); ++i) {
                if (s[i] == '\n') escaped += "\\n";
                else if (s[i] == '\r') escaped += "\\r";
                else if (s[i] == '\t') escaped += "\\t";
                else if (s[i] == '"') escaped += "\\\"";
                else escaped += s[i];
            }
            return "\"" + escaped + "\"";
        }
        case ValueType::Bool:
            return c.asBool() ? "true" : "false";
        case ValueType::Int:
            std::snprintf(buf, sizeof(buf), "0x%04X", static_cast<uint16_t>(c.asInt()));
            return buf;
        case ValueType::Long:
            std::snprintf(buf, sizeof(buf), "0x%08X", static_cast<uint32_t>(c.asInt()));
            return buf;
        case ValueType::Byte:
            std::snprintf(buf, sizeof(buf), "0x%02X", static_cast<uint8_t>(c.asInt()));
            return buf;
        case ValueType::Real: {
            // Use %g for compact representation, fall back to full precision
            std::snprintf(buf, sizeof(buf), "%g", c.asReal());
            return buf;
        }
        case ValueType::ULong:
            std::snprintf(buf, sizeof(buf), "0x%08X", static_cast<uint32_t>(c.asInt()));
            return buf;
        default:
            return "?";
    }
}

std::string IpoDumper::resolveScreenName(uint16_t index) const {
    // Screens are keyed by block ID; the PUSHREF operand2 is a scope-local index
    // that matches the screen's position in the block list. Try to find it.
    for (const auto& [id, screen] : ipo.screens) {
        if (id == index) {
            return screen.header.name;
        }
    }
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%02X", index);
    return buf;
}

std::string IpoDumper::resolveMenuName(uint16_t index) const {
    for (const auto& [id, menu] : ipo.menus) {
        if (id == index) {
            return menu.header.name;
        }
    }
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%02X", index);
    return buf;
}

std::string IpoDumper::resolveFunctionName(uint16_t blockId) const {
    auto it = ipo.functions.find(blockId);
    if (it != ipo.functions.end()) {
        return it->second.header.name;
    }
    char buf[16];
    std::snprintf(buf, sizeof(buf), "func_%02X", blockId);
    return buf;
}

// ============================================================================
// Source-level Mode — Collapses instruction patterns into INPA-like source
// ============================================================================

void IpoDumper::sourceFile(std::ostream& out) const {
    out << "// Decompiled INPA source (reconstructed)\n";
    out << "// Version: " << (int)ipo.header.versionHi << "."
        << (int)ipo.header.versionLo << "\n\n";
    sourceGlobals(out);
    sourceFunctions(out);
    sourceScreens(out);
    sourceMenus(out);
    sourceStateMachines(out);
}

void IpoDumper::sourceGlobals(std::ostream& out) const {
    if (ipo.globals.types.empty()) return;
    out << "// Global variables\n";
    for (size_t i = 1; i < ipo.globals.types.size(); ++i) {
        out << formatValueType(ipo.globals.types[i]) << " "
            << sourceGlobalName(static_cast<uint16_t>(i)) << ";\n";
    }
    out << "\n";
}

// Scan all instruction streams to count arguments pushed before each CALL.
// Returns a map: function blockId -> max number of arguments seen at call sites.
std::map<uint16_t, int> IpoDumper::inferFunctionArgCounts() const {
    std::map<uint16_t, int> argCounts;

    auto scanInstrs = [&](const std::vector<Instruction>& instrs) {
        for (size_t i = 0; i < instrs.size(); ++i) {
            if (static_cast<Opcode>(instrs[i].opcode) != Opcode::FRAME) continue;
            // Count pushes between FRAME and CALL/CALLE
            int argCount = 0;
            size_t j = i + 1;
            while (j < instrs.size()) {
                auto op = static_cast<Opcode>(instrs[j].opcode);
                if (op == Opcode::CALL) {
                    auto target = static_cast<CallTarget>(instrs[j].operand1);
                    if (target == CallTarget::UserFunction) {
                        uint16_t funcId = instrs[j].operand2;
                        argCounts[funcId] = std::max(argCounts[funcId], argCount);
                    }
                    break;
                }
                if (op == Opcode::CALLE) break;
                // ALU operations consume args but the net stack effect depends.
                // For simplicity, we only count LOAD/PUSHREF/LOADINOUTREF/PUSHIMM
                // as argument pushes. ALU is handled in the caller's expression.
                if (op == Opcode::LOAD || op == Opcode::PUSHREF ||
                    op == Opcode::LOADINOUTREF || op == Opcode::PUSHIMM) {
                    argCount++;
                } else if (op == Opcode::ALU) {
                    // Binary ALU pops 2, pushes 1 → net -1
                    // Unary ALU pops 1, pushes 1 → net 0
                    // We can't easily know unary vs binary here, so be conservative:
                    // if argCount >= 2, assume binary; else leave as-is.
                    if (argCount >= 2) argCount--;
                } else {
                    break;
                }
                j++;
            }
        }
    };

    // Scan functions
    for (const auto& [id, func] : ipo.functions) {
        scanInstrs(func.instructions);
    }
    // Scan screens (init, lines, controls)
    for (const auto& [id, screen] : ipo.screens) {
        if (screen.initFunc) scanInstrs(screen.initFunc->instructions);
        for (const auto& line : screen.lines) {
            if (line.func) scanInstrs(line.func->instructions);
            for (const auto& ctrl : line.controls) {
                if (ctrl.func) scanInstrs(ctrl.func->instructions);
            }
        }
    }
    // Scan menus (init, items)
    for (const auto& [id, menu] : ipo.menus) {
        if (menu.func) scanInstrs(menu.func->instructions);
        for (const auto& item : menu.items) {
            if (item.func) scanInstrs(item.func->instructions);
        }
    }
    // Scan state machines (init, states)
    for (const auto& [id, sm] : ipo.stateMachines) {
        if (sm.func) scanInstrs(sm.func->instructions);
        for (const auto& state : sm.states) {
            if (state.func) scanInstrs(state.func->instructions);
        }
    }

    return argCounts;
}

std::vector<std::string> IpoDumper::inferParamNames(int argCount) {
    std::vector<std::string> names;
    for (int i = 0; i < argCount; ++i) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "p_%02X", i);
        names.push_back(buf);
    }
    return names;
}

void IpoDumper::sourceFunctions(std::ostream& out) const {
    auto argCounts = inferFunctionArgCounts();
    for (const auto& [id, func] : ipo.functions) {
        auto it = argCounts.find(func.header.blockId);
        int argCount = (it != argCounts.end()) ? it->second : 0;
        auto paramNames = inferParamNames(argCount);

        out << func.header.name << "(";
        for (int i = 0; i < argCount; ++i) {
            if (i > 0) out << ", ";
            out << paramNames[i];
        }
        out << ")\n{\n";
        sourceInstructions(out, func.instructions, "    ", &paramNames);
        out << "}\n\n";
    }
}

void IpoDumper::sourceScreens(std::ostream& out) const {
    for (const auto& [id, screen] : ipo.screens) {
        out << "SCREEN " << screen.header.name << "()\n{\n";

        if (screen.initFunc && !screen.initFunc->instructions.empty()) {
            sourceInstructions(out, screen.initFunc->instructions, "    ");
        }

        for (size_t i = 0; i < screen.lines.size(); ++i) {
            const auto& line = screen.lines[i];
            out << "\n    LINE(\"" << line.header.arg1 << "\", \""
                << line.header.arg2 << "\")\n    {\n";
            if (line.func) {
                sourceInstructions(out, line.func->instructions, "        ");
            }
            for (const auto& ctrl : line.controls) {
                if (ctrl.func) {
                    sourceInstructions(out, ctrl.func->instructions, "        ");
                }
            }
            out << "    }\n";
        }

        out << "}\n\n";
    }
}

void IpoDumper::sourceMenus(std::ostream& out) const {
    for (const auto& [id, menu] : ipo.menus) {
        out << "MENU " << menu.header.name << "()\n{\n";

        if (menu.func && !menu.func->instructions.empty()) {
            out << "    INIT\n    {\n";
            sourceInstructions(out, menu.func->instructions, "        ");
            out << "    }\n";
        }

        for (const auto& item : menu.items) {
            out << "\n    ITEM(" << item.header.flags
                << ", \"" << item.header.arg1 << "\")\n    {\n";
            if (item.func) {
                sourceInstructions(out, item.func->instructions, "        ");
            }
            out << "    }\n";
        }

        out << "}\n\n";
    }
}

void IpoDumper::sourceStateMachines(std::ostream& out) const {
    for (const auto& [id, sm] : ipo.stateMachines) {
        out << "STATEMACHINE " << sm.header.name << "()\n{\n";

        if (sm.func && !sm.func->instructions.empty()) {
            out << "    INIT\n    {\n";
            sourceInstructions(out, sm.func->instructions, "        ");
            out << "    }\n";
        }

        for (const auto& state : sm.states) {
            out << "\n    STATE \"" << state.header.name << "\"\n    {\n";
            if (state.func) {
                sourceInstructions(out, state.func->instructions, "        ");
            }
            out << "    }\n";
        }

        out << "}\n\n";
    }
}

// Helper: format a value pushed onto the stack (for use as a function argument)
std::string IpoDumper::sourceFormatValue(const Instruction& instr,
                                         const std::vector<std::string>* paramNames) const {
    auto opcode = static_cast<Opcode>(instr.opcode);
    char buf[64];

    switch (opcode) {
        case Opcode::LOAD: {
            auto scope = static_cast<Scope>(instr.operand1);
            switch (scope) {
                case Scope::Const:
                    return formatConstantValue(instr.operand2);
                case Scope::Global:
                    return sourceGlobalName(instr.operand2);
                case Scope::Local:
                    return sourceLocalName(instr.operand2, paramNames);
                case Scope::Screen:
                    return resolveScreenName(instr.operand2);
                case Scope::Menu:
                    return resolveMenuName(instr.operand2);
                default:
                    std::snprintf(buf, sizeof(buf), "scope_%02x[%d]", instr.operand1, instr.operand2);
                    return buf;
            }
        }
        case Opcode::PUSHREF: {
            auto scope = static_cast<Scope>(instr.operand1);
            switch (scope) {
                case Scope::Global:
                    return sourceGlobalName(instr.operand2);
                case Scope::Local:
                    return sourceLocalName(instr.operand2, paramNames);
                case Scope::Screen:
                    return resolveScreenName(instr.operand2);
                case Scope::Menu:
                    return resolveMenuName(instr.operand2);
                default:
                    std::snprintf(buf, sizeof(buf), "ref_%02x[%d]", instr.operand1, instr.operand2);
                    return buf;
            }
        }
        case Opcode::LOADINOUTREF: {
            return sourceLocalName(instr.operand2, paramNames);
        }
        case Opcode::PUSHIMM: {
            switch (instr.operand1) {
                case 0x50: return instr.operand2 ? "TRUE" : "FALSE";
                case 0x51: {
                    auto v = static_cast<int16_t>(instr.operand2);
                    return std::to_string(v);
                }
                case 0x52: return std::to_string(instr.operand2 & 0xFF);
                case 0x53: {
                    int32_t longVal = static_cast<int16_t>(instr.operand2);
                    return std::to_string(longVal);
                }
                default: return formatConstantValue(instr.operand2);
            }
        }
        default:
            return "?";
    }
}

// Helper: global variable name
std::string IpoDumper::sourceGlobalName(uint16_t index) const {
    // Try to infer a name from __inpa_startup__ initialization patterns.
    // For now just use a short name.
    char buf[16];
    std::snprintf(buf, sizeof(buf), "g_%02X", index);
    return buf;
}

// Helper: local variable name
std::string IpoDumper::sourceLocalName(uint16_t index) const {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "l_%02X", index);
    return buf;
}

std::string IpoDumper::sourceLocalName(uint16_t index, const std::vector<std::string>* paramNames) const {
    if (paramNames && index < paramNames->size()) {
        return (*paramNames)[index];
    }
    return sourceLocalName(index);
}

// Helper: build an ALU expression string from two operands
static std::string buildAluExpr(const std::string& lhs, const std::string& rhs, const std::string& op) {
    if (op == "add") return lhs + " + " + rhs;
    if (op == "sub") return lhs + " - " + rhs;
    if (op == "mul") return lhs + " * " + rhs;
    if (op == "div") return lhs + " / " + rhs;
    if (op == "eq")  return lhs + " == " + rhs;
    if (op == "ne")  return lhs + " != " + rhs;
    if (op == "lt")  return lhs + " < " + rhs;
    if (op == "gt")  return lhs + " > " + rhs;
    if (op == "le")  return lhs + " <= " + rhs;
    if (op == "ge")  return lhs + " >= " + rhs;
    if (op == "and") return lhs + " && " + rhs;
    if (op == "or")  return lhs + " || " + rhs;
    if (op == "band") return lhs + " & " + rhs;
    if (op == "bor")  return lhs + " | " + rhs;
    if (op == "bxor") return lhs + " ^ " + rhs;
    return op + "(" + lhs + ", " + rhs + ")";
}

static std::string buildUnaryExpr(const std::string& val, const std::string& op) {
    if (op == "neg") return "-" + val;
    if (op == "not") return "!" + val;
    return op + "(" + val + ")";
}

// Helper: resolve a CALL/CALLE instruction to a function name
std::string IpoDumper::resolveCallName(const Instruction& instr) const {
    auto opcode = static_cast<Opcode>(instr.opcode);
    if (opcode == Opcode::CALL) {
        if (instr.operand1 == static_cast<uint8_t>(CallTarget::SystemFunction)) {
            const char* name = getSystemFunctionName(static_cast<uint8_t>(instr.operand2));
            return name ? name : "sys_unknown";
        } else {
            return resolveFunctionName(instr.operand2);
        }
    } else if (opcode == Opcode::CALLE) {
        if (instr.operand2 < ipo.constants.values.size()) {
            const auto& c = ipo.constants.values[instr.operand2];
            if (c.type == ValueType::String) {
                std::string sig = c.asString();
                auto sep = sig.find("::");
                if (sep != std::string::npos) {
                    auto end = sig.find(':', sep + 2);
                    return sig.substr(sep + 2, end - sep - 2);
                }
                return sig;
            }
        }
        return "dll_call";
    }
    return "unknown_call";
}

// Helper: resolve a PUSHR instruction to a target variable name
std::string IpoDumper::resolveStoreTarget(const Instruction& instr) const {
    auto scope = static_cast<Scope>(instr.operand1);
    switch (scope) {
        case Scope::Global: return sourceGlobalName(instr.operand2);
        case Scope::Local:  return sourceLocalName(instr.operand2);
        default: {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "var_%02x_%02x", instr.operand1, instr.operand2);
            return buf;
        }
    }
}

// Helper: check if instruction at 'pos' starts a condition expression
// (a sequence of pushes + ALU ops leading to a JMPNZ)
bool IpoDumper::isConditionStart(const std::vector<Instruction>& instrs,
                                  size_t pos, size_t end) const {
    auto op = static_cast<Opcode>(instrs[pos].opcode);
    // Conditions start with LOAD, PUSHIMM, or PUSHREF
    if (op != Opcode::LOAD && op != Opcode::PUSHIMM && op != Opcode::PUSHREF &&
        op != Opcode::LOADINOUTREF)
        return false;
    // Scan forward to see if we hit a JMPNZ before anything structural
    for (size_t s = pos; s < end && s < instrs.size(); ++s) {
        auto sop = static_cast<Opcode>(instrs[s].opcode);
        if (sop == Opcode::JMPNZ) return true;
        if (sop == Opcode::FRAME || sop == Opcode::CALL || sop == Opcode::CALLE ||
            sop == Opcode::RET || sop == Opcode::JMP || sop == Opcode::PUSHR)
            return false;
    }
    return false;
}

// Helper: build a condition expression string from instructions [start, jzAddr)
// The jzAddr instruction is a JMPNZ. We build the expression from the push/ALU
// sequence before it. The MOVE before JMPNZ is consumed silently.
std::string IpoDumper::buildCondition(const std::vector<Instruction>& instrs,
                                       uint16_t start, uint16_t jzAddr,
                                       const std::vector<std::string>* paramNames) const {
    std::vector<std::string> stack;
    for (size_t j = start; j < jzAddr; ++j) {
        auto op = static_cast<Opcode>(instrs[j].opcode);
        if (op == Opcode::LOAD || op == Opcode::PUSHREF ||
            op == Opcode::LOADINOUTREF || op == Opcode::PUSHIMM) {
            stack.push_back(sourceFormatValue(instrs[j], paramNames));
        } else if (op == Opcode::ALU) {
            if (stack.size() >= 2) {
                std::string rhs = stack.back(); stack.pop_back();
                std::string lhs = stack.back(); stack.pop_back();
                stack.push_back(buildAluExpr(lhs, rhs, formatAluOpLower(instrs[j].operand1)));
            } else if (stack.size() == 1) {
                std::string val = stack.back(); stack.pop_back();
                stack.push_back(buildUnaryExpr(val, formatAluOpLower(instrs[j].operand1)));
            }
        }
        // MOVE (pop) is consumed silently
    }
    return stack.empty() ? "..." : stack.back();
}

// The core source-level instruction emitter with control-flow reconstruction.
// Recognizes while loops, if/else blocks, and emits structured code.
void IpoDumper::sourceInstructions(std::ostream& out,
                                    const std::vector<Instruction>& instrs,
                                    const std::string& indent,
                                    const std::vector<std::string>* paramNames) const {
    // Pre-pass: collect jump info
    struct JzInfo { uint16_t target; };
    struct JmpInfo { uint16_t target; };
    std::map<uint16_t, JzInfo> jzMap;
    std::map<uint16_t, JmpInfo> jmpMap;
    std::set<uint16_t> allJumpTargets;

    for (size_t idx = 0; idx < instrs.size(); ++idx) {
        auto op = static_cast<Opcode>(instrs[idx].opcode);
        if (op == Opcode::JMPNZ) {
            jzMap[static_cast<uint16_t>(idx)] = { instrs[idx].operand2 };
            allJumpTargets.insert(instrs[idx].operand2);
        } else if (op == Opcode::JMP) {
            jmpMap[static_cast<uint16_t>(idx)] = { instrs[idx].operand2 };
            allJumpTargets.insert(instrs[idx].operand2);
        }
    }

    // Identify while loops: backward jmp(T) at addr B where T <= B
    // Pattern: T: [condition] jz(B+1) [body] B: jmp(T)
    struct WhileLoop {
        uint16_t condStart;
        uint16_t jzAddr;
        uint16_t bodyStart;
        uint16_t backJmp;
        uint16_t afterLoop;
    };
    std::map<uint16_t, WhileLoop> whileLoops;

    for (auto& [addr, info] : jmpMap) {
        if (info.target <= addr) {
            // Backward jump — find the jz near the target
            for (size_t s = info.target; s <= addr && s < instrs.size(); ++s) {
                auto it = jzMap.find(static_cast<uint16_t>(s));
                if (it != jzMap.end() && it->second.target > addr) {
                    WhileLoop wl;
                    wl.condStart = info.target;
                    wl.jzAddr = static_cast<uint16_t>(s);
                    wl.bodyStart = static_cast<uint16_t>(s + 1);
                    wl.backJmp = addr;
                    wl.afterLoop = static_cast<uint16_t>(addr + 1);
                    whileLoops[info.target] = wl;
                    break;
                }
            }
        }
    }

    // Identify if/else: jz(ELSE) where ELSE-1 is jmp(END)
    struct IfElseInfo {
        uint16_t jzAddr;
        uint16_t elseAddr;
        uint16_t endAddr;
    };
    std::map<uint16_t, IfElseInfo> ifElseMap;

    for (auto& [addr, info] : jzMap) {
        // Skip while loop conditions
        bool isWhileCond = false;
        for (auto& [wAddr, wl] : whileLoops) {
            if (addr == wl.jzAddr) { isWhileCond = true; break; }
        }
        if (isWhileCond) continue;

        uint16_t elseAddr = info.target;
        if (elseAddr > 0 && elseAddr <= instrs.size()) {
            auto jmpIt = jmpMap.find(static_cast<uint16_t>(elseAddr - 1));
            if (jmpIt != jmpMap.end() && jmpIt->second.target >= elseAddr) {
                // Check the jmp isn't a while back-edge
                bool isWhileBack = false;
                for (auto& [wAddr, wl] : whileLoops) {
                    if (elseAddr - 1 == wl.backJmp) { isWhileBack = true; break; }
                }
                if (!isWhileBack) {
                    IfElseInfo ie;
                    ie.jzAddr = addr;
                    ie.elseAddr = elseAddr;
                    ie.endAddr = jmpIt->second.target;
                    ifElseMap[addr] = ie;
                }
            }
        }
    }

    // Track which jz/jmp are consumed by structured constructs
    std::set<uint16_t> consumedJz;
    std::set<uint16_t> consumedJmp;
    for (auto& [addr, wl] : whileLoops) {
        consumedJz.insert(wl.jzAddr);
        consumedJmp.insert(wl.backJmp);
    }
    for (auto& [addr, ie] : ifElseMap) {
        consumedJz.insert(ie.jzAddr);
        consumedJmp.insert(static_cast<uint16_t>(ie.elseAddr - 1));
    }

    // Collect which goto targets are NOT consumed by structured blocks
    // These need labels emitted
    std::set<uint16_t> labelTargets;
    for (auto& [addr, info] : jmpMap) {
        if (consumedJmp.count(addr) == 0) {
            labelTargets.insert(info.target);
        }
    }
    for (auto& [addr, info] : jzMap) {
        if (consumedJz.count(addr) == 0) {
            labelTargets.insert(info.target);
        }
    }

    // Recursive emitter for a range [start, end)
    std::function<void(size_t, size_t, const std::string&)> emit;
    emit = [&](size_t start, size_t end, const std::string& ind) {
        size_t i = start;
        while (i < end && i < instrs.size()) {
            // Emit label if needed
            if (labelTargets.count(static_cast<uint16_t>(i))) {
                char lbl[16];
                std::snprintf(lbl, sizeof(lbl), "L_%04X:", static_cast<unsigned>(i));
                out << ind.substr(0, ind.size() > 2 ? ind.size() - 2 : 0) << lbl << "\n";
            }

            // Check: while loop head?
            auto wlIt = whileLoops.find(static_cast<uint16_t>(i));
            if (wlIt != whileLoops.end() && wlIt->second.backJmp < end) {
                const auto& wl = wlIt->second;
                std::string cond = buildCondition(instrs, wl.condStart, wl.jzAddr, paramNames);
                out << ind << "while (" << cond << ")\n";
                out << ind << "{\n";
                emit(wl.bodyStart, wl.backJmp, ind + "    ");
                out << ind << "}\n";
                i = wl.afterLoop;
                continue;
            }

            const auto& instr = instrs[i];
            auto opcode = static_cast<Opcode>(instr.opcode);

            // Check: condition start leading to a jz?
            if ((opcode == Opcode::LOAD || opcode == Opcode::PUSHIMM ||
                 opcode == Opcode::PUSHREF || opcode == Opcode::LOADINOUTREF) &&
                isConditionStart(instrs, i, end)) {
                // Find the jz
                uint16_t condJzAddr = 0;
                bool foundJz = false;
                for (size_t s = i; s < end && s < instrs.size(); ++s) {
                    if (static_cast<Opcode>(instrs[s].opcode) == Opcode::JMPNZ) {
                        condJzAddr = static_cast<uint16_t>(s);
                        foundJz = true;
                        break;
                    }
                }

                if (foundJz) {
                    uint16_t jzTarget = instrs[condJzAddr].operand2;

                    // If/else?
                    auto ieIt = ifElseMap.find(condJzAddr);
                    if (ieIt != ifElseMap.end() && ieIt->second.endAddr <= end) {
                        const auto& ie = ieIt->second;
                        std::string cond = buildCondition(instrs, static_cast<uint16_t>(i), condJzAddr, paramNames);
                        out << ind << "if (" << cond << ")\n";
                        out << ind << "{\n";
                        emit(condJzAddr + 1, ie.elseAddr - 1, ind + "    ");
                        out << ind << "}\n";
                        out << ind << "else\n";
                        out << ind << "{\n";
                        emit(ie.elseAddr, ie.endAddr, ind + "    ");
                        out << ind << "}\n";
                        i = ie.endAddr;
                        continue;
                    }

                    // Simple if (no else)?
                    if (jzTarget > condJzAddr && jzTarget <= end) {
                        std::string cond = buildCondition(instrs, static_cast<uint16_t>(i), condJzAddr, paramNames);
                        out << ind << "if (" << cond << ")\n";
                        out << ind << "{\n";
                        emit(condJzAddr + 1, jzTarget, ind + "    ");
                        out << ind << "}\n";
                        i = jzTarget;
                        continue;
                    }

                    // Fallthrough: condition didn't match a structured pattern
                    // Emit as goto
                    std::string cond = buildCondition(instrs, static_cast<uint16_t>(i), condJzAddr);
                    char buf[64];
                    std::snprintf(buf, sizeof(buf), "L_%04X", jzTarget);
                    out << ind << "if (!(" << cond << ")) goto " << buf << ";\n";
                    i = condJzAddr + 1;
                    continue;
                }
            }

            // FRAME + pushes + CALL → function call
            if (opcode == Opcode::FRAME) {
                std::vector<std::string> args;
                size_t j = i + 1;
                bool foundCall = false;
                while (j < end && j < instrs.size()) {
                    auto nextOp = static_cast<Opcode>(instrs[j].opcode);
                    if (nextOp == Opcode::CALL || nextOp == Opcode::CALLE) {
                        foundCall = true;
                        break;
                    }
                    if (nextOp == Opcode::ALU) {
                        if (args.size() >= 2) {
                            std::string rhs = args.back(); args.pop_back();
                            std::string lhs = args.back(); args.pop_back();
                            args.push_back(buildAluExpr(lhs, rhs, formatAluOpLower(instrs[j].operand1)));
                        } else if (args.size() == 1) {
                            std::string val = args.back(); args.pop_back();
                            args.push_back(buildUnaryExpr(val, formatAluOpLower(instrs[j].operand1)));
                        }
                        j++;
                        continue;
                    }
                    if (nextOp == Opcode::LOAD || nextOp == Opcode::PUSHREF ||
                        nextOp == Opcode::LOADINOUTREF || nextOp == Opcode::PUSHIMM) {
                        args.push_back(sourceFormatValue(instrs[j], paramNames));
                        j++;
                        continue;
                    }
                    break;
                }
                if (foundCall) {
                    std::string funcName = resolveCallName(instrs[j]);
                    out << ind << funcName << "(";
                    for (size_t a = 0; a < args.size(); ++a) {
                        if (a > 0) out << ", ";
                        out << args[a];
                    }
                    out << ");\n";
                    i = j + 1;
                    continue;
                }
                i++;
                continue;
            }

            // LOAD/PUSHIMM + PUSHR + MOVE → simple assignment
            if ((opcode == Opcode::LOAD || opcode == Opcode::PUSHIMM) &&
                i + 2 < end &&
                static_cast<Opcode>(instrs[i+1].opcode) == Opcode::PUSHR &&
                static_cast<Opcode>(instrs[i+2].opcode) == Opcode::MOVE) {
                std::string value = sourceFormatValue(instr, paramNames);
                std::string target = resolveStoreTarget(instrs[i+1]);
                out << ind << target << " = " << value << ";\n";
                i += 3;
                continue;
            }

            // Expression + PUSHR + MOVE → computed assignment
            if (opcode == Opcode::LOAD || opcode == Opcode::PUSHIMM ||
                opcode == Opcode::PUSHREF || opcode == Opcode::LOADINOUTREF) {
                std::vector<std::string> stack;
                size_t j = i;
                bool handled = false;
                while (j < end && j < instrs.size()) {
                    auto op = static_cast<Opcode>(instrs[j].opcode);
                    if (op == Opcode::LOAD || op == Opcode::PUSHREF ||
                        op == Opcode::LOADINOUTREF || op == Opcode::PUSHIMM) {
                        stack.push_back(sourceFormatValue(instrs[j], paramNames));
                        j++;
                    } else if (op == Opcode::ALU) {
                        if (stack.size() >= 2) {
                            std::string rhs = stack.back(); stack.pop_back();
                            std::string lhs = stack.back(); stack.pop_back();
                            stack.push_back(buildAluExpr(lhs, rhs, formatAluOpLower(instrs[j].operand1)));
                        } else if (stack.size() == 1) {
                            std::string val = stack.back(); stack.pop_back();
                            stack.push_back(buildUnaryExpr(val, formatAluOpLower(instrs[j].operand1)));
                        }
                        j++;
                    } else if (op == Opcode::PUSHR || op == Opcode::PUSHREFSTORE) {
                        if (!stack.empty()) {
                            std::string value = stack.back(); stack.pop_back();
                            std::string target;
                            if (op == Opcode::PUSHR) {
                                target = resolveStoreTarget(instrs[j]);
                            } else {
                                // PUSHREFSTORE: dereference the ref at (scope, index)
                                auto refScope = static_cast<Scope>(instrs[j].operand1);
                                if (refScope == Scope::Global) {
                                    target = sourceGlobalName(instrs[j].operand2);
                                } else if (refScope == Scope::Local) {
                                    target = sourceLocalName(instrs[j].operand2, paramNames);
                                } else {
                                    char buf[32];
                                    std::snprintf(buf, sizeof(buf), "ref_%02x_%02x", instrs[j].operand1, instrs[j].operand2);
                                    target = buf;
                                }
                            }
                            out << ind << target << " = " << value << ";\n";
                            j++;
                            if (j < end && static_cast<Opcode>(instrs[j].opcode) == Opcode::MOVE) j++;
                            i = j;
                            handled = true;
                        }
                        break;
                    } else if (op == Opcode::MOVE) {
                        j++;
                    } else {
                        break;
                    }
                }
                if (handled) continue;
                // Expression pattern didn't complete. Skip consumed instructions
                // silently (matching original .ips behavior) to avoid noise from
                // orphaned pushes that don't form a recognizable pattern.
                if (j > i) {
                    i = j;
                    continue;
                }
                out << ind << "// " << decompileInstruction(instr) << "\n";
                i++;
                continue;
            }

            // JMP
            if (opcode == Opcode::JMP) {
                // Skip if consumed by while or if/else
                if (consumedJmp.count(static_cast<uint16_t>(i)) == 0) {
                    char buf[32];
                    std::snprintf(buf, sizeof(buf), "goto L_%04X;", instr.operand2);
                    out << ind << buf << "\n";
                }
                i++;
                continue;
            }

            // JMPNZ standalone (shouldn't happen if condition analysis is complete)
            if (opcode == Opcode::JMPNZ) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "if (...) goto L_%04X;", instr.operand2);
                out << ind << buf << "\n";
                i++;
                continue;
            }

            // Silent opcodes
            if (opcode == Opcode::ALU || opcode == Opcode::MOVE ||
                opcode == Opcode::ALLOC || opcode == Opcode::NOP ||
                opcode == Opcode::PUSHR || opcode == Opcode::PUSHREFSTORE) {
                i++;
                continue;
            }

            // RET
            if (opcode == Opcode::RET) {
                out << ind << "return;\n";
                i++;
                continue;
            }

            // LOGTABLE
            if (opcode == Opcode::LOGTABLE) {
                out << ind << "// logtable(" << instr.operand2 << ")\n";
                i++;
                continue;
            }

            // Fallback
            out << ind << "// " << decompileInstruction(instr) << "\n";
            i++;
        }
    };

    emit(0, instrs.size(), indent);
}

} // namespace Inpa
