#include "ipo_types.h"
#include <stdexcept>
#include <cstring>

namespace Inpa {

bool StackEntry::asBool() const {
    if (std::holds_alternative<bool>(value)) return std::get<bool>(value);
    if (std::holds_alternative<int32_t>(value)) return std::get<int32_t>(value) != 0;
    if (std::holds_alternative<double>(value)) return std::get<double>(value) != 0.0;
    if (std::holds_alternative<std::string>(value)) return !std::get<std::string>(value).empty();
    return false;
}

int32_t StackEntry::asInt() const {
    if (std::holds_alternative<int32_t>(value)) return std::get<int32_t>(value);
    if (std::holds_alternative<bool>(value)) return std::get<bool>(value) ? 1 : 0;
    if (std::holds_alternative<double>(value)) return static_cast<int32_t>(std::get<double>(value));
    if (std::holds_alternative<std::string>(value)) {
        try { return std::stoi(std::get<std::string>(value)); } catch (...) { return 0; }
    }
    return 0;
}

double StackEntry::asReal() const {
    if (std::holds_alternative<double>(value)) return std::get<double>(value);
    if (std::holds_alternative<int32_t>(value)) return static_cast<double>(std::get<int32_t>(value));
    if (std::holds_alternative<bool>(value)) return std::get<bool>(value) ? 1.0 : 0.0;
    if (std::holds_alternative<std::string>(value)) {
        try { return std::stod(std::get<std::string>(value)); } catch (...) { return 0.0; }
    }
    return 0.0;
}

std::string StackEntry::asString() const {
    if (std::holds_alternative<std::string>(value)) return std::get<std::string>(value);
    if (std::holds_alternative<int32_t>(value)) return std::to_string(std::get<int32_t>(value));
    if (std::holds_alternative<double>(value)) return std::to_string(std::get<double>(value));
    if (std::holds_alternative<bool>(value)) return std::get<bool>(value) ? "TRUE" : "FALSE";
    return "";
}

int32_t StackEntry::asLong() const {
    return asInt();
}

static const SystemFunctionInfo SYSTEM_FUNCTIONS[] = {
    { 0x00, "setmenutitle", "(in: string title)" },
    { 0x01, "setmenu", "(in: MENU handle)" },
    { 0x02, "setitem", "(in: int ItemNum, in: string ItemText, in: bool Enabled)" },
    { 0x03, "settitle", "(in: string title)" },
    { 0x04, "setscreen", "(in: SCREEN handle, in: bool cyclic)" },
    { 0x05, "setstatemachine", "(in: STATEMACHINE handle)" },
    { 0x06, "setstate", "(in: STATE handle)" },
    { 0x07, "callstatemachine", "(in: STATEMACHINE handle)" },
    { 0x08, "returnstatemachine", "()" },
    { 0x09, "settimer", "(in: int timernum, in: int timeval)" },
    { 0x0a, "testtimer", "(in: int timernum, out: bool expiredflag)" },
    { 0x0b, "setjobstatus", "(in: int JobStatus)" },
    { 0x0c, "exit", "()" },
    { 0x0d, "exitwindows", "()" },
    { 0x0e, "scriptselect", "(in: string ScriptSelectIniFile)" },
    { 0x0f, "scriptchange", "(in: string NewScriptFile)" },
    { 0x10, "select", "(in: bool MultipleSelectFlag)" },
    { 0x11, "deselect", "()" },
    { 0x12, "control", "()" },
    { 0x13, "start", "()" },
    { 0x14, "stop", "()" },
    { 0x15, "getapistring", "(in: bool ArgNumFlag, in: bool FullScreenFlag, out: string ApiString)" },
    { 0x16, "togglelist", "(in: bool MultipleSelectFlag, in: bool ArgNumFlag, out: string ApiToggleString)" },
    { 0x17, "printscreen", "()" },
    { 0x18, "printfile", "(out: int ErrorCode, in: string FileName, in: string PrinterName, in: string PrinterPort, in: bool ErrorMsgFlag)" },
    { 0x1a, "setcolor", "(in: int ForeColor, in: int BackColor)" },
    { 0x1b, "delay", "(in: int Time)" },
    { 0x1c, "getdate", "(out: string date)" },
    { 0x1d, "gettime", "(out: string time)" },
    { 0x1e, "realtostring", "(in: real value, in: string format, out: string result)" },
    { 0x1f, "stringtoreal", "(in: string value, out: real result)" },
    { 0x20, "inttostring", "(in: int value, out: string result)" },
    { 0x21, "stringtoint", "(in: string value, out: int result)" },
    { 0x22, "hexconvert", "(in: string HexString, out: int high, out: int mid, out: int low, out: int seg)" },
    { 0x23, "strcat", "(out: string dest, in: string left, in: string right)" },
    { 0x24, "strlen", "(out: int length, in: string str)" },
    { 0x25, "midstr", "(out: string result, in: string str, in: int start, in: int length)" },
    { 0x26, "realtoint", "(in: real value, out: int result)" },
    { 0x27, "inttoreal", "(in: int value, out: real result)" },
    { 0x28, "bytetoint", "(in: byte value, out: int result)" },
    { 0x29, "inttolong", "(in: int value, out: long result)" },
    { 0x2a, "longtoreal", "(in: long value, out: real result)" },
    { 0x2b, "PEMInitialisiere", "(out: bool Result)" },
    { 0x2c, "PEMProtokollKopf", "(out: bool Result)" },
    { 0x2d, "PEMProtokollZeile", "(out: bool Result)" },
    { 0x2e, "PEMSGZ_Kopfzeile", "(out: bool Result)" },
    { 0x2f, "PEMTrennLinie", "(out: bool Result)" },
    { 0x30, "PEMEndLinie", "(out: bool Result)" },
    { 0x31, "PEMLoescheTabZeilenPuffer", "(out: bool Result)" },
    { 0x32, "PEMUebertrageTabZeilenPuffer", "(out: bool Result)" },
    { 0x33, "PEMProtokollAusgabe", "(out: bool Result)" },
    { 0x34, "PEMDruckeEtikett", "(out: bool Result)" },
    { 0x36, "PEMPrintFormular", "(out: bool Result)" },
    { 0x37, "PEMPrinter_ff", "(out: bool Result)" },
    { 0x38, "PEMFree_mem", "(out: bool Result)" },
    { 0x39, "PEMLoad_formular", "(out: bool Result)" },
    { 0x3a, "PEMDefault_druckfeld", "(out: bool Result)" },
    { 0x3b, "PEMDefault_besetzen", "(out: bool Result)" },
    { 0x3c, "PEMForget_formular", "(out: bool Result)" },
    { 0x3d, "PEMWrite_druckfeld", "(out: bool Result)" },
    { 0x3e, "getinputstate", "(out: int InputState)" },
    { 0x3f, "inputtext", "(out: string text, in: string Title, in: string Text)" },
    { 0x40, "inputnum", "(out: real val, in: string BoxTitle, in: string BoxText, in: real minval, in: real maxval)" },
    { 0x41, "inputhex", "(out: string hex, in: string Title, in: string Text, in: string Min, in: string Max)" },
    { 0x42, "inputdigital", "(out: int value, in: string Title, in: string Text, in: string OffText, in: string OnText)" },
    { 0x43, "input2text", "(out: string str1, out: string str2, in: string BoxTitle, in: string BoxText, in: string BoxStr1, in: string BoxStr2)" },
    { 0x44, "input2hexnum", "(out: string hexstr, out: int num, in: string BoxTitle, in: string BoxText, in: string BoxStr1, in: string BoxStr2, in: string MinHexStr, in: string MaxHexStr, in: int minnum, in: int maxnum)" },
    { 0x45, "input2hex", "(out: string hexstr1, out: string hexstr2, in: string BoxTitle, in: string BoxText, in: string BoxStr1, in: string BoxStr2, in: string MinHexStr1, in: string MaxHexStr1, in: string MinHexStr2, in: string MaxHexStr2)" },
    { 0x46, "inputint", "(out: int value, in: string Title, in: string Text, in: int Min, in: int Max)" },
    { 0x47, "input2int", "(out: int val1, out: int val2, in: string BoxTitle, in: string BoxText, in: string BoxStr1, in: string BoxStr2, in: int min1, in: int max1, in: int min2, in: int max2)" },
    { 0x48, "text", "(in: int row, in: int col, in: string text)" },
    { 0x49, "textout", "(in: string text, in: int row, in: int col)" },
    { 0x4a, "ftextout", "(in: string text, in: int row, in: int col, in: int fontsize, in: int fontattr)" },
    { 0x4b, "digitalout", "(in: bool val, in: int row, in: int col, in: string TrueText, in: string FalseText)" },
    { 0x4c, "analogout", "(in: real val, in: int row, in: int col, in: real min, in: real max, in: real minvalid, in: real maxvalid, in: string format)" },
    { 0x4d, "multianalogout", "(in: real val, in: int row, in: int col, in: real min, in: real max, in: real minvalid, in: real maxvalid, in: string format, in: int mode)" },
    { 0x4e, "hexdump", "(in: int row, in: int col, in: string data, in: int len)" },
    { 0x4f, "ftextclear", "(in: string text, in: int row, in: int col, in: int textsize, in: int textattr)" },
    { 0x50, "clearrect", "(in: int row, in: int col, in: int width, in: int height)" },
    { 0x51, "blankscreen", "()" },
    { 0x52, "messagebox", "(in: string Title, in: string Text)" },
    { 0x53, "infobox", "(in: string Title, in: string Text)" },
    { 0x54, "userboxopen", "(in: int BoxNum, in: int row, in: int col, in: int height, in: int width, in: string TitleStr, in: string TextStr)" },
    { 0x55, "userboxclose", "(in: int BoxNum)" },
    { 0x56, "userboxftextout", "(in: int BoxNum, in: string Text, in: int Row, in: int Col, in: int ForeColor, in: int BackColor)" },
    { 0x57, "userboxclear", "(in: int BoxNum)" },
    { 0x58, "userboxsetcolor", "(in: int BoxNum, in: int ForeColor, in: int BackColor)" },
    { 0x59, "winhelp", "(in: string helpfile)" },
    { 0x5a, "winhelpkey", "(in: string helpfile, in: string key)" },
    { 0x5b, "callwin", "(in: string cmdline)" },
    { 0x5c, "viewopen", "(in: string FileNameStr, in: string TitleStr)" },
    { 0x5d, "viewclose", "()" },
    { 0x5e, "simnum", "(out: real val, in: string BoxTitle, in: string BoxText, in: real minval, in: real maxval)" },
    { 0x5f, "simdigital", "(out: bool val, in: string BoxTitle, in: string BoxText, in: string FalseStr, in: string TrueStr)" },
    { 0x60, "INPAapiInit", "()" },
    { 0x61, "INPAapiEnd", "()" },
    { 0x62, "INPAapiJob", "(in: string ecu, in: string Job, in: string Arg1, in: string Arg2)" },
    { 0x63, "INPAapiResultText", "(out: string ResultText, in: string ApiResult, in: int ApiSet, in: string Format)" },
    { 0x64, "INPAapiResultInt", "(out: int ResultInt, in: string ApiResult, in: int ApiSet)" },
    { 0x65, "INPAapiResultSets", "(out: int sets)" },
    { 0x66, "INPAapiResultDigital", "(out: bool ResultValue, in: string ApiResult, in: int ApiSet)" },
    { 0x67, "INPAapiResultAnalog", "(out: real ResultValue, in: string ApiResult, in: int ApiSet)" },
    { 0x68, "INPAapiResultBinary", "(in: string ApiResult, in: int ApiSet)" },
    { 0x69, "INPAapiCheckJobStatus", "(in: string RefStr)" },
    { 0x6a, "INPAapiFsLesen2", "(in: string ecu, in: string FileName)" },
    { 0x6b, "INPAapiFsLesen", "(in: string ecu, in: string FileName)" },
    { 0x6c, "INPAapiFsMode", "(in: int FsMode, in: string FsFileMode, in: string PreInfoFile, in: string PostInfoFile, in: string ApiFsJobName)" },
    { 0x6d, "INP1apiInit", "(out: bool rc)" },
    { 0x6e, "INP1apiEnd", "()" },
    { 0x6f, "INP1apiJob", "(in: string ecu, in: string Job, in: string Arg1, in: string Arg2)" },
    { 0x70, "INP1apiState", "(out: int ApiState)" },
    { 0x71, "INP1apiResultText", "(out: bool rc, out: string ResultText, in: string ApiResult, in: int ApiSet, in: string Format)" },
    { 0x72, "INP1apiResultInt", "(out: bool rc, out: int ResultInt, in: string ApiResult, in: int ApiSet)" },
    { 0x73, "INP1apiResultSets", "(out: bool rc, out: int sets)" },
    { 0x74, "INP1apiResultReal", "(out: bool rc, out: real ResultValue, in: string ApiResult, in: int ApiSet)" },
    { 0x75, "INP1apiResultBinary", "(out: bool rc, in: string ApiResult, in: int ApiSet)" },
    { 0x76, "INP1apiErrorCode", "(out: int ErrorCode)" },
    { 0x77, "INP1apiErrorText", "(out: string ErrorText)" },
    { 0x78, "GetBinaryDataString", "(out: string DataString, out: int DataStringLen)" },
    { 0x79, "fileopen", "(in: string FileName, in: string OpenMode)" },
    { 0x7a, "fileclose", "()" },
    { 0x7b, "filewrite", "(in: string str)" },
    { 0x7c, "fileread", "(out: string str, out: bool EOF)" },
    { 0x7d, "DTMFindLogUnit", "(out: bool rc, in: string LogUnit)" },
    { 0x7e, "DTMGetSGVar", "(out: string SGVar, in: string SGArt)" },
    { 0x7f, "DTMGetSGArt", "(out: string SGArt, in: string SGVar)" },
    { 0x80, "DTMGetVarWert", "(out: string VarWert, in: string VarName)" },
    { 0x81, "DTMSetupGetVarWert", "(out: string VarWert, in: string VarName)" },
    { 0x82, "DTMSetupGetStartPosition", "()" },
    { 0x83, "DTMSetupGetNextAssoc", "(out: bool rc, inout: string VarName, inout: string VarWert)" },
    { 0x84, "DTMLogUnitEintragen", "(in: string LogUnit)" },
    { 0x85, "DTMSGEintragen", "(in: string SGArt, in: string SGVar)" },
    { 0x86, "DTMLoescheAuftrag", "()" },
    { 0x87, "DTMVariableEintragen", "(in: string VarName, in: string VarWert)" },
    { 0x88, "DTMVariableLoeschen", "(out: bool rc, in: string VarName)" },
    { 0x89, "DTMLoescheAlleVariablen", "()" },
    { 0x8a, "DTMSetupVariableEintragen", "(in: string VarName, in: string VarWert)" },
    { 0x8b, "DTMSetupVariableLoeschen", "(out: bool rc, in: string VarName)" },
    { 0x8c, "StrArrayCreate", "(out: bool rc, out: int hStrArray)" },
    { 0x8d, "StrArrayDestroy", "(in: int hStrArray)" },
    { 0x8e, "StrArrayWrite", "(in: int hStrArray, in: int index, in: string str)" },
    { 0x8f, "StrArrayRead", "(in: int hStrArray, in: int index, out: string str)" },
    { 0x90, "StrArrayGetElementCount", "(in: int hStrArray, out: int ElementCount)" },
    { 0x91, "StrArrayDelete", "(in: int hStrArray)" },
    { 0x92, "SPSInit", "()" },
    { 0x93, "SPSEnd", "()" },
    { 0x94, "SPSLeseVonSPS", "(...)" },
    { 0x95, "SPSSendeAnSPS", "(...)" },
    { 0x96, "SPSLeseVakWerte", "(...)" },
    { 0x97, "ApiJobFsLesenFAB", "(out: int rc, in: string sgvar, out: int edifehler, out: string jobstatus, out: int fehler, out: int saetze)" },
    { 0x98, "ApiResultFsLesenFAB", "(out: int rc, out: int ausgeblendet, in: int satz)" },
    { 0x99, "ELDIOpenStartDialog", "(in: string CommandParameter, out: int ResultCode)" },
    { 0x9a, "CreateStructure", "(out: long handle, in: int length)" },
    { 0x9b, "SetStructureMode", "(in: int ReadWrite)" },
    { 0x9c, "StructureByte", "(in: long handle, in: int Offset, inout: byte value)" },
    { 0x9d, "StructureInt", "(in: long handle, in: int Offset, inout: int value)" },
    { 0x9e, "StructureLong", "(in: long handle, in: int Offset, inout: long value)" },
    { 0x9f, "StructureString", "(in: long handle, in: int Offset, in: int length, inout: string value)" },
    { 0xa1, "setitemrepeat", "(in: int ItemNum, in: bool Enabled)" },
};

const SystemFunctionInfo* getSystemFunctionInfo(uint8_t id) {
    for (const auto& fn : SYSTEM_FUNCTIONS) {
        if (fn.id == id) return &fn;
    }
    return nullptr;
}

const char* getSystemFunctionName(uint8_t id) {
    auto* info = getSystemFunctionInfo(id);
    return info ? info->name : nullptr;
}

std::vector<ParamDir> parseSystemFunctionSignature(uint8_t funcId) {
    auto* info = getSystemFunctionInfo(funcId);
    if (!info || !info->signature) return {};

    std::vector<ParamDir> result;
    const char* sig = info->signature;
    const char* p = sig;

    // Skip leading '('
    if (*p == '(') p++;

    while (*p && *p != ')') {
        // Skip whitespace
        while (*p == ' ') p++;
        if (*p == ')') break;

        // Parse direction prefix
        ParamDir dir = ParamDir::In;
        if (std::strncmp(p, "inout:", 6) == 0) {
            dir = ParamDir::InOut;
            p += 6;
        } else if (std::strncmp(p, "out:", 4) == 0) {
            dir = ParamDir::Out;
            p += 4;
        } else if (std::strncmp(p, "in:", 3) == 0) {
            dir = ParamDir::In;
            p += 3;
        }

        result.push_back(dir);

        // Skip to next comma or closing paren
        while (*p && *p != ',' && *p != ')') p++;
        if (*p == ',') p++;
    }

    return result;
}

} // namespace Inpa
