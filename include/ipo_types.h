#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <variant>
#include <optional>
#include <memory>

namespace Inpa {

// ============================================================================
// Value Types (canonical v5.x vocabulary)
// ============================================================================
enum class ValueType : uint8_t {
    Void    = 0x00,
    Bool    = 0x01,
    Byte    = 0x02,
    Int     = 0x03,     // s16 LE
    Long    = 0x04,     // s32 LE
    Real    = 0x05,     // f64 LE
    String  = 0x06,     // newline-terminated
    ULong   = 0x07,     // u32 LE
    Numeric = 0x08,     // 4 bytes, ASCII-LONG coercible
    Object  = 0x09,
};

// ============================================================================
// Block Types
// ============================================================================
enum class BlockType : uint8_t {
    Screen       = 0x01,
    Menu         = 0x02,
    StateMachine = 0x03,
    LogicTable   = 0x04,
    Function     = 0x05,
    GlobalData   = 0x11,
    ConstantData = 0x12,
    ScreenFunc   = 0x21,
    LineFunc     = 0x22,
    ControlFunc  = 0x23,
    MenuItemFunc = 0x24,
    StateFunc    = 0x25,
};

// ============================================================================
// VM Opcodes
// ============================================================================
enum class Opcode : uint8_t {
    LOAD         = 0x01,
    PUSHREF      = 0x02,
    LOADINOUTREF = 0x03,
    NOP          = 0x04,
    MOVE         = 0x05,
    PUSHR        = 0x06,
    PUSHREFSTORE = 0x07,
    ALLOC        = 0x08,
    ALU          = 0x09,
    JMP          = 0x0a,
    JMPNZ        = 0x0b,
    CALL         = 0x0c,
    CALLE        = 0x0d,
    RET          = 0x0e,
    FRAME        = 0x0f,
    LOGTABLE     = 0x10,
    PUSHIMM      = 0x11,
};

// ============================================================================
// ALU Operations
// ============================================================================
enum class AluOp : uint8_t {
    ADD  = 0x60,
    SUB  = 0x61,
    MUL  = 0x62,
    DIV  = 0x63,
    LT   = 0x64,
    GT   = 0x65,
    LE   = 0x66,
    GE   = 0x67,
    EQ   = 0x68,
    NE   = 0x69,
    AND  = 0x6A,
    OR   = 0x6B,
    XOR  = 0x6C,
    NEG  = 0x6D,
    NOT  = 0x6E,
    BAND = 0x6F,
    BOR  = 0x70,
    BXOR = 0x71,
};

// ============================================================================
// Variable Scope
// ============================================================================
enum class Scope : uint8_t {
    Global       = 0x00,
    Const        = 0x01,
    Local        = 0x02,
    Screen       = 0x40,
    Menu         = 0x41,
    StateMachine = 0x42,
};

// ============================================================================
// Call Target
// ============================================================================
enum class CallTarget : uint8_t {
    UserFunction   = 0x80,
    SystemFunction = 0x81,
};

// ============================================================================
// System Functions (158 functions, IDs 0x00-0xA1)
// ============================================================================
enum class SystemFunction : uint8_t {
    setmenutitle         = 0x00,
    setmenu              = 0x01,
    setitem              = 0x02,
    settitle             = 0x03,
    setscreen            = 0x04,
    setstatemachine      = 0x05,
    setstate             = 0x06,
    callstatemachine     = 0x07,
    returnstatemachine   = 0x08,
    settimer             = 0x09,
    testtimer            = 0x0a,
    setjobstatus         = 0x0b,
    exit                 = 0x0c,
    exitwindows          = 0x0d,
    scriptselect         = 0x0e,
    scriptchange         = 0x0f,
    select               = 0x10,
    deselect             = 0x11,
    control              = 0x12,
    start                = 0x13,
    stop                 = 0x14,
    getapistring         = 0x15,
    togglelist           = 0x16,
    printscreen          = 0x17,
    printfile            = 0x18,
    setcolor             = 0x1a,
    delay                = 0x1b,
    getdate              = 0x1c,
    gettime              = 0x1d,
    realtostring         = 0x1e,
    stringtoreal         = 0x1f,
    inttostring          = 0x20,
    stringtoint          = 0x21,
    hexconvert           = 0x22,
    strcat               = 0x23,
    strlen               = 0x24,
    midstr               = 0x25,
    realtoint            = 0x26,
    inttoreal            = 0x27,
    bytetoint            = 0x28,
    inttolong            = 0x29,
    longtoreal           = 0x2a,
    PEMInitialisiere     = 0x2b,
    PEMProtokollKopf     = 0x2c,
    PEMProtokollZeile    = 0x2d,
    PEMSGZ_Kopfzeile     = 0x2e,
    PEMTrennLinie        = 0x2f,
    PEMEndLinie          = 0x30,
    PEMLoescheTabZeilenPuffer      = 0x31,
    PEMUebertrageTabZeilenPuffer   = 0x32,
    PEMProtokollAusgabe  = 0x33,
    PEMDruckeEtikett     = 0x34,
    PEMPrintFormular     = 0x36,
    PEMPrinter_ff        = 0x37,
    PEMFree_mem          = 0x38,
    PEMLoad_formular     = 0x39,
    PEMDefault_druckfeld = 0x3a,
    PEMDefault_besetzen  = 0x3b,
    PEMForget_formular   = 0x3c,
    PEMWrite_druckfeld   = 0x3d,
    getinputstate        = 0x3e,
    inputtext            = 0x3f,
    inputnum             = 0x40,
    inputhex             = 0x41,
    inputdigital         = 0x42,
    input2text           = 0x43,
    input2hexnum         = 0x44,
    input2hex            = 0x45,
    inputint             = 0x46,
    input2int            = 0x47,
    text                 = 0x48,
    textout              = 0x49,
    ftextout             = 0x4a,
    digitalout           = 0x4b,
    analogout            = 0x4c,
    multianalogout       = 0x4d,
    hexdump              = 0x4e,
    ftextclear           = 0x4f,
    clearrect            = 0x50,
    blankscreen          = 0x51,
    messagebox           = 0x52,
    infobox              = 0x53,
    userboxopen          = 0x54,
    userboxclose         = 0x55,
    userboxftextout      = 0x56,
    userboxclear         = 0x57,
    userboxsetcolor      = 0x58,
    winhelp              = 0x59,
    winhelpkey           = 0x5a,
    callwin              = 0x5b,
    viewopen             = 0x5c,
    viewclose            = 0x5d,
    simnum               = 0x5e,
    simdigital           = 0x5f,
    INPAapiInit          = 0x60,
    INPAapiEnd           = 0x61,
    INPAapiJob           = 0x62,
    INPAapiResultText    = 0x63,
    INPAapiResultInt     = 0x64,
    INPAapiResultSets    = 0x65,
    INPAapiResultDigital = 0x66,
    INPAapiResultAnalog  = 0x67,
    INPAapiResultBinary  = 0x68,
    INPAapiCheckJobStatus= 0x69,
    INPAapiFsLesen2      = 0x6a,
    INPAapiFsLesen       = 0x6b,
    INPAapiFsMode        = 0x6c,
    INP1apiInit          = 0x6d,
    INP1apiEnd           = 0x6e,
    INP1apiJob           = 0x6f,
    INP1apiState         = 0x70,
    INP1apiResultText    = 0x71,
    INP1apiResultInt     = 0x72,
    INP1apiResultSets    = 0x73,
    INP1apiResultReal    = 0x74,
    INP1apiResultBinary  = 0x75,
    INP1apiErrorCode     = 0x76,
    INP1apiErrorText     = 0x77,
    GetBinaryDataString  = 0x78,
    fileopen             = 0x79,
    fileclose            = 0x7a,
    filewrite            = 0x7b,
    fileread             = 0x7c,
    DTMFindLogUnit       = 0x7d,
    DTMGetSGVar          = 0x7e,
    DTMGetSGArt          = 0x7f,
    DTMGetVarWert        = 0x80,
    DTMSetupGetVarWert   = 0x81,
    DTMSetupGetStartPosition = 0x82,
    DTMSetupGetNextAssoc = 0x83,
    DTMLogUnitEintragen  = 0x84,
    DTMSGEintragen       = 0x85,
    DTMLoescheAuftrag    = 0x86,
    DTMVariableEintragen = 0x87,
    DTMVariableLoeschen  = 0x88,
    DTMLoescheAlleVariablen = 0x89,
    DTMSetupVariableEintragen = 0x8a,
    DTMSetupVariableLoeschen  = 0x8b,
    StrArrayCreate       = 0x8c,
    StrArrayDestroy      = 0x8d,
    StrArrayWrite        = 0x8e,
    StrArrayRead         = 0x8f,
    StrArrayGetElementCount = 0x90,
    StrArrayDelete       = 0x91,
    SPSInit              = 0x92,
    SPSEnd               = 0x93,
    SPSLeseVonSPS        = 0x94,
    SPSSendeAnSPS        = 0x95,
    SPSLeseVakWerte      = 0x96,
    ApiJobFsLesenFAB     = 0x97,
    ApiResultFsLesenFAB  = 0x98,
    ELDIOpenStartDialog  = 0x99,
    CreateStructure      = 0x9a,
    SetStructureMode     = 0x9b,
    StructureByte        = 0x9c,
    StructureInt         = 0x9d,
    StructureLong        = 0x9e,
    StructureString      = 0x9f,
    setitemrepeat        = 0xa1,
};

// ============================================================================
// Type Markers (for ALLOC / PUSHIMM)
// ============================================================================
enum class TypeMarker : uint8_t {
    Bool   = 0x50,
    Int    = 0x51,
    Byte   = 0x52,
    Long   = 0x53,
    Real   = 0x54,
    String = 0x55,
    Object = 0x56,
    ULong  = 0x57,
};

// ============================================================================
// Value representation
// ============================================================================
using Value = std::variant<std::monostate, bool, int32_t, double, std::string>;

struct StackEntry {
    ValueType type = ValueType::Void;
    uint8_t flags = 1;  // ByValue = 1
    Value value;
    
    // For reference descriptors
    bool isRef = false;
    Scope refScope = Scope::Global;
    int refIndex = 0;
    // Frame offset at the time the reference was created. Only meaningful
    // for Local scope references — captures the caller's frame so a ref
    // passed into a callee can still resolve to the correct stack slot.
    size_t refFrameOffset = 0;
    
    StackEntry() = default;
    explicit StackEntry(ValueType t, const Value& v) : type(t), value(v) {}
    
    bool asBool() const;
    int32_t asInt() const;
    double asReal() const;
    std::string asString() const;
    int32_t asLong() const;
};

// ============================================================================
// Instruction (4 bytes)
// ============================================================================
struct Instruction {
    uint8_t opcode = 0;
    uint8_t operand1 = 0;
    uint16_t operand2 = 0;
    uint32_t raw = 0;  // Original 32-bit word
};

// ============================================================================
// Block Headers
// ============================================================================
struct IpoHeader {
    uint8_t versionHi = 0;
    uint8_t versionLo = 0;
    std::string magic;
};

struct BlockHeader {
    BlockType type = BlockType::Function;
    std::string name;
    uint16_t blockId = 0;
    uint16_t flags = 0;
    std::string arg1;
    std::string arg2;
    uint8_t marker = 0;
    uint16_t size = 0;
};

// ============================================================================
// Block Types
// ============================================================================
struct FunctionBlock {
    BlockHeader header;
    std::vector<Instruction> instructions;
};

struct GlobalsBlock {
    BlockHeader header;
    std::vector<ValueType> types;
};

struct ConstantsBlock {
    BlockHeader header;
    std::vector<StackEntry> values;
};

struct ControlBlock {
    BlockHeader header;
    std::optional<FunctionBlock> func;
};

struct LineBlock {
    BlockHeader header;
    std::optional<FunctionBlock> func;
    std::vector<ControlBlock> controls;
};

struct ScreenBlock {
    BlockHeader header;
    std::vector<LineBlock> lines;
    std::optional<FunctionBlock> allocFunc;
    std::optional<FunctionBlock> initFunc;
};

struct MenuItemBlock {
    BlockHeader header;
    std::optional<FunctionBlock> func;
};

struct MenuBlock {
    BlockHeader header;
    std::optional<FunctionBlock> func;
    std::vector<MenuItemBlock> items;
};

struct StateBlock {
    BlockHeader header;
    std::optional<FunctionBlock> func;
};

struct StateMachineBlock {
    BlockHeader header;
    std::optional<FunctionBlock> func;
    std::vector<StateBlock> states;
};

// ============================================================================
// Complete IPO File
// ============================================================================
struct IpoFile {
    IpoHeader header;
    GlobalsBlock globals;
    ConstantsBlock constants;
    std::map<uint16_t, FunctionBlock> functions;
    std::map<uint16_t, ScreenBlock> screens;
    std::map<uint16_t, MenuBlock> menus;
    std::map<uint16_t, StateMachineBlock> stateMachines;
};

// ============================================================================
// Return Address
// ============================================================================
struct ReturnAddress {
    const FunctionBlock* block = nullptr;
    size_t ip = 0;
    uint16_t blockId = 0;
};

// ============================================================================
// Call Frame
// ============================================================================
struct CallFrame {
    ReturnAddress returnAddress;
    size_t savedFrameOffset = 0;
    size_t markerPosition = 0;
};

// ============================================================================
// System Function Signature
// ============================================================================
struct SystemFunctionInfo {
    uint8_t id;
    const char* name;
    const char* signature;
};

const SystemFunctionInfo* getSystemFunctionInfo(uint8_t id);
const char* getSystemFunctionName(uint8_t id);

// Parameter direction for system function signatures
enum class ParamDir { In, Out, InOut };

// Parse a system function signature and return the direction of each parameter.
// Returns empty vector if signature is not found or cannot be parsed.
std::vector<ParamDir> parseSystemFunctionSignature(uint8_t funcId);

} // namespace Inpa
