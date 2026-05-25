#include "ipo_parser.h"
#include <cstring>
#include <fstream>

namespace Inpa {

static const char* MAGIC = "TEST-Infotext";
static const uint8_t SEPARATOR = 0x0a;

// ============================================================================
// v1.x Translation Tables
// ============================================================================

ValueType IpoParser::v1ConstantTypeToV5(uint8_t raw) {
    switch (raw) {
        case 0x01: return ValueType::Bool;
        case 0x02: return ValueType::Int;
        case 0x03: return ValueType::Real;
        case 0x04: return ValueType::String;
        case 0x05: return ValueType::Long;
        default:
            throw std::runtime_error("Unknown v1.x constant type byte: 0x" + std::to_string(raw));
    }
}

ValueType IpoParser::v1GlobalTypeToV5(uint8_t raw) {
    switch (raw) {
        case 0x00: return ValueType::Void;
        case 0x01: return ValueType::Bool;
        case 0x02: return ValueType::Int;
        case 0x03: return ValueType::Real;
        case 0x04: return ValueType::String;
        case 0x05: return ValueType::Long;
        case 0x06: return ValueType::ULong;  // handle type
        default:
            throw std::runtime_error("Unknown v1.x global type byte: 0x" + std::to_string(raw));
    }
}

uint8_t IpoParser::v1OpcodeToV5(uint8_t raw) {
    switch (raw) {
        case 0x0d: return 0x0e;  // RET
        case 0x0e: return 0x0f;  // FRAME
        case 0x0f: return 0x0d;  // CALLE
        case 0x10: return 0x11;  // PUSHIMM
        default: return raw;
    }
}

uint8_t IpoParser::v1TypeMarkerToV5(uint8_t raw) {
    switch (raw) {
        case 0x50: return 0x50;  // BOOL
        case 0x51: return 0x51;  // INT
        case 0x52: return 0x54;  // REAL
        case 0x53: return 0x55;  // STRING
        case 0x54: return 0x53;  // LONG
        default: return raw;
    }
}

// ============================================================================
// Construction
// ============================================================================

IpoParser::IpoParser(const std::vector<uint8_t>& data) : bytes(data) {}

IpoParser::IpoParser(const uint8_t* data, size_t len) : bytes(data, data + len) {}

// ============================================================================
// Main Parse
// ============================================================================

IpoFile IpoParser::parse() {
    IpoFile file;
    file.header = parseHeader();

    while (offset < bytes.size()) {
        auto blockHeader = parseBlockHeader();
        if (blockHeader.type == static_cast<BlockType>(0) && blockHeader.name.empty() && blockHeader.size == 0) {
            break;  // Invalid/empty header
        }
        parseBlock(file, blockHeader);
    }

    return file;
}

// ============================================================================
// Header Parsing
// ============================================================================

IpoHeader IpoParser::parseHeader() {
    IpoHeader hdr;
    hdr.versionHi = readU8();
    hdr.versionLo = readU8();
    hdr.magic = readStringUntil(SEPARATOR);

    if (hdr.magic != MAGIC) {
        throw std::runtime_error("Invalid magic: expected '" + std::string(MAGIC) + "', got '" + hdr.magic + "'");
    }

    versionHi = hdr.versionHi;
    return hdr;
}

BlockHeader IpoParser::parseBlockHeader() {
    BlockHeader hdr;
    if (offset >= bytes.size()) {
        return hdr;
    }

    hdr.type = static_cast<BlockType>(readU8());
    hdr.name = readStringUntil(SEPARATOR);
    hdr.blockId = readU16LE();
    hdr.flags = readU16LE();
    hdr.arg1 = readStringUntil(SEPARATOR);
    hdr.arg2 = readStringUntil(SEPARATOR);
    hdr.marker = readU8();
    hdr.size = readU16LE();

    return hdr;
}

// ============================================================================
// Block Parsing
// ============================================================================

void IpoParser::parseBlock(IpoFile& file, const BlockHeader& header) {
    switch (header.type) {
        case BlockType::GlobalData:
            file.globals = parseGlobals(header);
            break;

        case BlockType::ConstantData:
            file.constants = parseConstants(header);
            break;

        case BlockType::Function: {
            auto func = parseFunction(header);
            file.functions[header.blockId] = std::move(func);
            break;
        }

        case BlockType::Screen: {
            auto screen = parseScreen(header);
            file.screens[header.blockId] = std::move(screen);
            break;
        }

        case BlockType::Menu: {
            auto menu = parseMenu(header);
            file.menus[header.blockId] = std::move(menu);
            break;
        }

        case BlockType::StateMachine: {
            auto sm = parseStateMachine(header);
            file.stateMachines[header.blockId] = std::move(sm);
            break;
        }

        case BlockType::ScreenFunc:
        case BlockType::LineFunc:
        case BlockType::ControlFunc:
        case BlockType::MenuItemFunc:
        case BlockType::StateFunc: {
            // Orphan sub-functions - store as generic functions
            auto func = parseFunction(header);
            file.functions[header.blockId] = std::move(func);
            break;
        }

        case BlockType::LogicTable:
        default:
            // Skip unknown block types (LogicTable data blocks)
            skipBytes(header.size);
            break;
    }
}

// ============================================================================
// Globals
// ============================================================================

GlobalsBlock IpoParser::parseGlobals(const BlockHeader& header) {
    GlobalsBlock block;
    block.header = header;
    bool isV1 = (versionHi == 1);

    for (uint16_t i = 0; i < header.size; i++) {
        uint8_t raw = readU8();
        if (isV1) {
            block.types.push_back(v1GlobalTypeToV5(raw));
        } else {
            block.types.push_back(static_cast<ValueType>(raw));
        }
    }

    return block;
}

// ============================================================================
// Constants
// ============================================================================

ConstantsBlock IpoParser::parseConstants(const BlockHeader& header) {
    ConstantsBlock block;
    block.header = header;
    bool isV1 = (versionHi == 1);

    for (uint16_t i = 0; i < header.size; i++) {
        auto entry = isV1 ? parseConstantV1() : parseConstantV5();
        block.values.push_back(std::move(entry));
    }

    return block;
}

StackEntry IpoParser::parseConstantV5() {
    ValueType type = static_cast<ValueType>(readU8());
    Value value;

    switch (type) {
        case ValueType::Bool:
            value = readU8() != 0;
            break;
        case ValueType::Byte:
            value = static_cast<int32_t>(readU8());
            break;
        case ValueType::Int:
            value = static_cast<int32_t>(readS16LE());
            break;
        case ValueType::Long:
            value = readS32LE();
            break;
        case ValueType::Real:
            value = readF64LE();
            break;
        case ValueType::String:
            value = readStringUntil(SEPARATOR);
            break;
        case ValueType::ULong:
        case ValueType::Numeric:
        case ValueType::Object:
            value = readS32LE();
            break;
        default:
            value = std::monostate{};
            break;
    }

    return StackEntry(type, value);
}

StackEntry IpoParser::parseConstantV1() {
    uint8_t raw = readU8();
    ValueType type = v1ConstantTypeToV5(raw);
    Value value;

    switch (raw) {
        case 0x01:  // BOOL
            value = readU8() != 0;
            break;
        case 0x02:  // INT
            value = static_cast<int32_t>(readS16LE());
            break;
        case 0x03:  // REAL
            value = readF64LE();
            break;
        case 0x04:  // STRING
            value = readStringUntil(SEPARATOR);
            break;
        case 0x05:  // LONG
            value = readS32LE();
            break;
    }

    return StackEntry(type, value);
}

// ============================================================================
// Functions (Instructions)
// ============================================================================

FunctionBlock IpoParser::parseFunction(const BlockHeader& header) {
    FunctionBlock func;
    func.header = header;
    bool isV1 = (versionHi == 1);

    for (uint16_t i = 0; i < header.size; i++) {
        uint32_t raw = readU32LE();
        uint8_t rawOpcode = raw & 0xff;

        uint8_t opcode = isV1 ? v1OpcodeToV5(rawOpcode) : rawOpcode;
        uint8_t rawOperand1 = (raw >> 8) & 0xff;
        uint8_t operand1 = rawOperand1;

        // Remap TypeMarker for ALLOC / PUSHIMM in v1.x
        if (isV1 && (opcode == static_cast<uint8_t>(Opcode::ALLOC) || opcode == static_cast<uint8_t>(Opcode::PUSHIMM))) {
            operand1 = v1TypeMarkerToV5(rawOperand1);
        }

        Instruction instr;
        instr.opcode = opcode;
        instr.operand1 = operand1;
        instr.operand2 = (raw >> 16) & 0xffff;
        instr.raw = raw;

        func.instructions.push_back(instr);
    }

    return func;
}

// ============================================================================
// Screen
// ============================================================================

ScreenBlock IpoParser::parseScreen(const BlockHeader& header) {
    ScreenBlock screen;
    screen.header = header;

    // The screen header block itself contains the alloc function
    screen.allocFunc = parseFunction(header);

    // Expect ScreenFunc (0x21) immediately after
    if (peekU8() == static_cast<uint8_t>(BlockType::ScreenFunc)) {
        auto funcHeader = parseBlockHeader();
        screen.initFunc = parseFunction(funcHeader);
    }

    // Parse LineFunc (0x22) blocks
    while (peekU8() == static_cast<uint8_t>(BlockType::LineFunc)) {
        auto lineHeader = parseBlockHeader();
        auto lineFunc = parseFunction(lineHeader);

        LineBlock line;
        line.header = lineHeader;
        line.func = std::move(lineFunc);

        // Check for ControlFunc (0x23) after line
        while (peekU8() == static_cast<uint8_t>(BlockType::ControlFunc)) {
            auto ctrlHeader = parseBlockHeader();
            auto ctrlFunc = parseFunction(ctrlHeader);
            ControlBlock ctrl;
            ctrl.header = ctrlHeader;
            ctrl.func = std::move(ctrlFunc);
            line.controls.push_back(std::move(ctrl));
        }

        screen.lines.push_back(std::move(line));
    }

    return screen;
}

// ============================================================================
// Menu
// ============================================================================

MenuBlock IpoParser::parseMenu(const BlockHeader& header) {
    MenuBlock menu;
    menu.header = header;

    // Menu header block contains the init function
    menu.func = parseFunction(header);

    // Parse MenuItemFunc (0x24) blocks
    while (peekU8() == static_cast<uint8_t>(BlockType::MenuItemFunc)) {
        auto itemHeader = parseBlockHeader();
        auto itemFunc = parseFunction(itemHeader);
        MenuItemBlock item;
        item.header = itemHeader;
        item.func = std::move(itemFunc);
        menu.items.push_back(std::move(item));
    }

    return menu;
}

// ============================================================================
// State Machine
// ============================================================================

StateMachineBlock IpoParser::parseStateMachine(const BlockHeader& header) {
    StateMachineBlock sm;
    sm.header = header;

    // StateMachine header block contains the init function
    sm.func = parseFunction(header);

    // Parse StateFunc (0x25) blocks
    while (peekU8() == static_cast<uint8_t>(BlockType::StateFunc)) {
        auto stateHeader = parseBlockHeader();
        auto stateFunc = parseFunction(stateHeader);
        StateBlock state;
        state.header = stateHeader;
        state.func = std::move(stateFunc);
        sm.states.push_back(std::move(state));
    }

    return sm;
}

// ============================================================================
// Buffer Reading
// ============================================================================

uint8_t IpoParser::peekU8() const {
    if (offset >= bytes.size()) return 0xFF;
    return bytes[offset];
}

uint8_t IpoParser::readU8() {
    return bytes[offset++];
}

uint16_t IpoParser::readU16LE() {
    uint16_t val = bytes[offset] | (bytes[offset + 1] << 8);
    offset += 2;
    return val;
}

int16_t IpoParser::readS16LE() {
    return static_cast<int16_t>(readU16LE());
}

uint32_t IpoParser::readU32LE() {
    uint32_t val = bytes[offset]
                 | (bytes[offset + 1] << 8)
                 | (bytes[offset + 2] << 16)
                 | (bytes[offset + 3] << 24);
    offset += 4;
    return val;
}

int32_t IpoParser::readS32LE() {
    return static_cast<int32_t>(readU32LE());
}

double IpoParser::readF64LE() {
    union { uint64_t u; double d; } conv;
    conv.u = static_cast<uint64_t>(readU32LE())
           | (static_cast<uint64_t>(readU32LE()) << 32);
    return conv.d;
}

std::string IpoParser::readStringUntil(uint8_t terminator) {
    size_t start = offset;
    while (offset < bytes.size() && bytes[offset] != terminator) {
        offset++;
    }
    // IPO files use Latin-1 (ISO 8859-1) encoding — convert to UTF-8
    std::string result;
    result.reserve((offset - start) * 2);  // worst case
    for (size_t j = start; j < offset; ++j) {
        uint8_t ch = bytes[j];
        if (ch < 0x80) {
            result.push_back(static_cast<char>(ch));
        } else {
            // Latin-1 0x80-0xFF → UTF-8 two-byte sequence
            result.push_back(static_cast<char>(0xC0 | (ch >> 6)));
            result.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
        }
    }
    offset++;  // Skip terminator
    return result;
}

void IpoParser::skipBytes(size_t count) {
    offset += count;
}

// ============================================================================
// Convenience
// ============================================================================

IpoFile parseIpo(const std::vector<uint8_t>& data) {
    IpoParser parser(data);
    return parser.parse();
}

IpoFile parseIpoFile(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open file: " + filepath);
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
    return parseIpo(data);
}

} // namespace Inpa
