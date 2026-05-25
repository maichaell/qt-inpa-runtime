#pragma once

#include "ipo_types.h"
#include <vector>
#include <stdexcept>

namespace Inpa {

class IpoParser {
public:
    explicit IpoParser(const std::vector<uint8_t>& data);
    explicit IpoParser(const uint8_t* data, size_t len);

    IpoFile parse();

private:
    std::vector<uint8_t> bytes;
    size_t offset = 0;
    uint8_t versionHi = 0;

    // v1.x translation tables
    static ValueType v1ConstantTypeToV5(uint8_t raw);
    static ValueType v1GlobalTypeToV5(uint8_t raw);
    static uint8_t v1OpcodeToV5(uint8_t raw);
    static uint8_t v1TypeMarkerToV5(uint8_t raw);

    IpoHeader parseHeader();
    BlockHeader parseBlockHeader();
    void parseBlock(IpoFile& file, const BlockHeader& header);

    GlobalsBlock parseGlobals(const BlockHeader& header);
    ConstantsBlock parseConstants(const BlockHeader& header);
    StackEntry parseConstantV5();
    StackEntry parseConstantV1();
    FunctionBlock parseFunction(const BlockHeader& header);

    ScreenBlock parseScreen(const BlockHeader& header);
    MenuBlock parseMenu(const BlockHeader& header);
    StateMachineBlock parseStateMachine(const BlockHeader& header);

    // Buffer reading
    uint8_t peekU8() const;
    uint8_t readU8();
    uint16_t readU16LE();
    int16_t readS16LE();
    uint32_t readU32LE();
    int32_t readS32LE();
    double readF64LE();
    std::string readStringUntil(uint8_t terminator);
    void skipBytes(size_t count);
};

IpoFile parseIpo(const std::vector<uint8_t>& data);
IpoFile parseIpoFile(const std::string& filepath);

} // namespace Inpa
