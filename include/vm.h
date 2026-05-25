#pragma once

#include "ipo_types.h"
#include "execution_context.h"
#include "ui_provider.h"
#include <QObject>
#include <QFile>
#include <QTextStream>
#include <QWidget>
#include <functional>
#include <map>
#include <optional>

namespace Inpa {

// Forward declarations
class ScreenExecutor;
class StateMachineExecutor;

// ============================================================================
// VM State
// ============================================================================
struct VMState {
    size_t ip = 0;
    const FunctionBlock* currentBlock = nullptr;
    int condition = 0;
    bool running = false;
};

// ============================================================================
// VM - Bytecode interpreter
// ============================================================================
class VM : public QObject {
    Q_OBJECT

public:
    explicit VM(const IpoFile& ipoFile, UIProvider* ui, QObject* parent = nullptr);

    // Main entry point
    void run();

    // Execute a specific function block
    void execute(const FunctionBlock* block, ExecutionContext* ctx);
    void executeBlock(const FunctionBlock* block, ExecutionContext* ctx);

    // Screen / Menu / State Machine APIs
    void setScreen(int screenId, bool cyclic);
    void setMenu(int menuHandle);
    void executeMenuItem(const FunctionBlock* itemFunc);
    void setStateMachine(int smHandle);
    void setState(const QString& stateName);
    void callStateMachine(int smHandle);
    void returnStateMachine();

    // Accessors
    const IpoFile& getIpo() const { return ipo; }
    UIProvider* getUI() const { return ui; }
    ScreenExecutor* getScreenExecutor() const { return screenExec; }
    StateMachineExecutor* getStateMachineExecutor() const { return stateMachineExec; }
    ExecutionContext* getGlobalContext() const { return globalCtx.get(); }

    // File I/O base path (directory containing the .ipo file)
    void setBasePath(const QString& path) { basePath = path; }
    QString getBasePath() const { return basePath; }

    // System function overrides
    using SystemFuncOverride = std::function<void(ExecutionContext*, VM*)>;
    void setSystemFunctionOverride(uint8_t funcId, SystemFuncOverride handler);

    // Parent widget for modal dialogs
    void setParentWidget(QWidget* widget) { parentWidget = widget; }

signals:
    void scriptExit();
    void error(const QString& message);

private:
    const IpoFile& ipo;
    UIProvider* ui;
    VMState state;
    std::unique_ptr<ExecutionContext> globalCtx;
    std::vector<CallFrame> callStack;

    // Executors
    ScreenExecutor* screenExec = nullptr;
    StateMachineExecutor* stateMachineExec = nullptr;

    // System function overrides
    std::map<uint8_t, SystemFuncOverride> systemFunctionOverrides;

    // Instruction execution
    void executeInstruction(const Instruction& instr, ExecutionContext* ctx);

    // Opcode implementations
    void opLoad(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx);
    void opPushRef(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx);
    void opLoadInOutRef(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx);
    void opMove(uint16_t operand2, ExecutionContext* ctx);
    void opPushR(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx);
    void opPushRefStore(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx);
    void opAlloc(uint8_t operand1, ExecutionContext* ctx);
    void opAlu(uint8_t operand1, ExecutionContext* ctx);
    void opJmp(uint16_t operand2);
    bool opJmpNZ(uint16_t operand2);
    void opCall(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx);
    void opCallE(uint16_t operand2, ExecutionContext* ctx);
    void doReturn(ExecutionContext* ctx);
    void opFrame(ExecutionContext* ctx);
    void opLogTable(uint16_t operand2, ExecutionContext* ctx);
    void opPushImm(uint8_t operand1, uint16_t operand2, ExecutionContext* ctx);

    // System function dispatch
    void callSystemFunction(uint8_t funcId, ExecutionContext* ctx);

    // Internal system functions
    void handleInternalFunction(uint8_t funcId, ExecutionContext* ctx);

    // Helpers
    Scope decodeScope(uint8_t byte) const;

    // File I/O
    struct FileHandle {
        std::unique_ptr<QFile> file;
        std::unique_ptr<QTextStream> stream;
        QString mode;  // "r", "w", "a"
    };
    std::unique_ptr<FileHandle> openFile;  // INPA only supports one file at a time
    QString basePath;  // Base path for resolving relative file paths

    // Structure memory management
    struct StructureBuffer {
        std::vector<uint8_t> data;
    };
    std::map<int32_t, StructureBuffer> structures;
    int32_t nextStructureHandle = 1;
    int currentStructureMode = 0;  // 0=write-to-buffer, 1=read-from-buffer

    int32_t createStructure(int length);
    void setStructureMode(int32_t handle, int mode);
    uint8_t readStructureByte(int32_t handle, int offset);
    void writeStructureByte(int32_t handle, int offset, uint8_t value);
    int16_t readStructureInt(int32_t handle, int offset);
    void writeStructureInt(int32_t handle, int offset, int16_t value);
    int32_t readStructureLong(int32_t handle, int offset);
    void writeStructureLong(int32_t handle, int offset, int32_t value);
    std::string readStructureString(int32_t handle, int offset, int length);
    void writeStructureString(int32_t handle, int offset, const std::string& value);

    // String array management
    struct StringArray {
        std::vector<std::string> elements;
    };
    std::map<int32_t, StringArray> stringArrays;
    int32_t nextStringArrayHandle = 1;

    // EDIABAS state
    std::string lastSgbd;

    // Input dialog state (for getinputstate)
    int lastInputState = 2;  // 0=OK, 1=Cancel, 2=No dialog yet

    // Parent widget for modal dialogs
    QWidget* parentWidget = nullptr;

    // Input dialog helpers
    void showInputDialogText(ExecutionContext* ctx);
    void showInputDialogNum(ExecutionContext* ctx);
    void showInputDialogHex(ExecutionContext* ctx);
    void showInputDialogDigital(ExecutionContext* ctx);
    void showInputDialog2Text(ExecutionContext* ctx);
    void showInputDialog2HexNum(ExecutionContext* ctx);
    void showInputDialog2Hex(ExecutionContext* ctx);
    void showInputDialog2Int(ExecutionContext* ctx);
    void showSimNum(ExecutionContext* ctx);
    void showSimDigital(ExecutionContext* ctx);
};

} // namespace Inpa
