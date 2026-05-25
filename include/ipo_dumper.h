#pragma once

#include "ipo_types.h"
#include <string>
#include <ostream>

namespace Inpa {

struct DumpOptions {
    bool showRaw = true;       // Show raw bytes [XX XX XX XX]
    bool showAddress = true;   // Show instruction address
    bool resolveLabels = true; // Show jump target labels
    bool showComments = true;  // Show inline comments
    bool decompile = false;    // Higher-level pseudo-source output
    bool sourceLevel = false;  // Source-like output (collapses push+call into function calls)
};

class IpoDumper {
public:
    explicit IpoDumper(const IpoFile& ipo, DumpOptions opts = {});

    /// Dump the entire IPO file to a string.
    std::string dump() const;

    /// Dump the entire IPO file to an output stream.
    void dump(std::ostream& out) const;

    /// Dump a single function block.
    std::string dumpFunction(const FunctionBlock& func) const;

private:
    const IpoFile& ipo;
    DumpOptions options;

    // ---- Raw assembly mode ----
    void dumpHeader(std::ostream& out) const;
    void dumpFunctions(std::ostream& out) const;
    void dumpScreens(std::ostream& out) const;
    void dumpMenus(std::ostream& out) const;
    void dumpStateMachines(std::ostream& out) const;

    void dumpFunctionBlock(std::ostream& out, const FunctionBlock& func,
                           const std::string& label = "") const;
    void dumpInstructions(std::ostream& out,
                          const std::vector<Instruction>& instrs) const;

    // ---- Decompiled mode ----
    void decompileFile(std::ostream& out) const;
    void decompileGlobals(std::ostream& out) const;
    void decompileFunctions(std::ostream& out) const;
    void decompileScreens(std::ostream& out) const;
    void decompileMenus(std::ostream& out) const;
    void decompileStateMachines(std::ostream& out) const;
    void decompileInstructions(std::ostream& out,
                               const std::vector<Instruction>& instrs,
                               const std::string& indent) const;
    std::string decompileInstruction(const Instruction& instr) const;

    // ---- Source-level mode ----
    void sourceFile(std::ostream& out) const;
    void sourceGlobals(std::ostream& out) const;
    void sourceFunctions(std::ostream& out) const;
    void sourceScreens(std::ostream& out) const;
    void sourceMenus(std::ostream& out) const;
    void sourceStateMachines(std::ostream& out) const;
    void sourceInstructions(std::ostream& out,
                            const std::vector<Instruction>& instrs,
                            const std::string& indent,
                            const std::vector<std::string>* paramNames = nullptr) const;
    std::string sourceFormatValue(const Instruction& instr,
                                  const std::vector<std::string>* paramNames = nullptr) const;
    std::string sourceGlobalName(uint16_t index) const;
    std::string sourceLocalName(uint16_t index) const;
    std::string sourceLocalName(uint16_t index, const std::vector<std::string>* paramNames) const;
    std::string resolveCallName(const Instruction& instr) const;
    std::string resolveStoreTarget(const Instruction& instr) const;
    bool isConditionStart(const std::vector<Instruction>& instrs,
                          size_t pos, size_t end) const;
    std::string buildCondition(const std::vector<Instruction>& instrs,
                               uint16_t start, uint16_t jzAddr,
                               const std::vector<std::string>* paramNames = nullptr) const;

    // Function signature inference: scan all call sites to determine arg counts
    std::map<uint16_t, int> inferFunctionArgCounts() const;
    static std::vector<std::string> inferParamNames(int argCount);

    // Formatting helpers (shared)
    static std::string formatOpcode(uint8_t opcode);
    static std::string formatAluOp(uint8_t op);
    static std::string formatAluOpLower(uint8_t op);
    static std::string formatScope(uint8_t scope);
    static std::string formatValueType(ValueType type);
    std::string formatConstant(uint16_t index) const;
    std::string formatConstantValue(uint16_t index) const;
    std::string formatCallTarget(uint8_t op1, uint16_t op2) const;
    std::string resolveScreenName(uint16_t index) const;
    std::string resolveMenuName(uint16_t index) const;
    std::string resolveFunctionName(uint16_t blockId) const;
};

} // namespace Inpa
