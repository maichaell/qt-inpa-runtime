#pragma once

#include "ipo_types.h"
#include "execution_context.h"
#include "vm.h"
#include <QObject>
#include <QTimer>
#include <memory>

namespace Inpa {

class UIProvider;

// ============================================================================
// Screen Executor - manages screen lifecycle and cyclic execution
//
// Fully async design: each cycle is scheduled via QTimer::singleShot so the
// Qt event loop runs freely between cycles. F-keys and repaints are processed
// in the gaps between cycles.
// ============================================================================
class ScreenExecutor : public QObject {
    Q_OBJECT

public:
    explicit ScreenExecutor(const ScreenBlock& screen, VM* vm,
                           ExecutionContext* sharedCtx, QObject* parent = nullptr);

    void start(bool frequent);
    void stop();
    void pause();
    void resume();

    bool isRunning() const { return running; }
    bool isPaused() const { return paused; }
    bool isFrequent() const { return frequentFlag; }

    const ScreenBlock& getScreen() const { return screen; }

signals:
    void cycleComplete();
    void error(const QString& message);

private:
    void scheduleCycle();
    void executeCycle();
    void executeInitPhase();
    void executeLinePhase();
    void executeBlock(const FunctionBlock* block);

    const ScreenBlock& screen;
    VM* vm;
    ExecutionContext* ctx;

    bool running = false;
    bool paused = false;
    bool frequentFlag = false;
    bool allocDone = false;

    int cycleInterval = 200;  // ms between cycles
    int cycleFirstVisibleLine = 0;
    static constexpr int LINE_HEIGHT = 4;
};

} // namespace Inpa
