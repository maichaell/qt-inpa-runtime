#include "screen_executor.h"
#include "ui_provider.h"
#include <QDebug>
#include <QTimer>

namespace Inpa {

ScreenExecutor::ScreenExecutor(const ScreenBlock& scr, VM* vmPtr,
                                ExecutionContext* sharedCtx, QObject* parent)
    : QObject(parent)
    , screen(scr)
    , vm(vmPtr)
    , ctx(sharedCtx)
{
}

void ScreenExecutor::start(bool frequent) {
    running = true;
    paused = false;
    frequentFlag = frequent;
    allocDone = false;

    auto* ui = vm->getUI();
    ui->setScreen(screen.header.blockId, frequent);
    ui->setTotalLines(static_cast<int>(screen.lines.size()));
    ui->blankScreen();

    // Schedule first cycle — does NOT block the event loop
    scheduleCycle();
}

void ScreenExecutor::stop() {
    running = false;
    // Any pending singleShot will check running and bail out
}

void ScreenExecutor::pause() {
    paused = true;
}

void ScreenExecutor::resume() {
    paused = false;
    if (running && frequentFlag) {
        scheduleCycle();
    }
}

void ScreenExecutor::scheduleCycle() {
    if (!running) return;

    // Defer execution to the event loop so F-keys / repaints can be processed
    QTimer::singleShot(0, this, [this]() {
        executeCycle();
    });
}

void ScreenExecutor::executeCycle() {
    if (!running || paused) return;

    executeInitPhase();
    if (!running) return;

    executeLinePhase();
    if (!running) return;

    emit cycleComplete();

    // Schedule next cycle after the interval (if cyclic)
    if (frequentFlag && running) {
        QTimer::singleShot(cycleInterval, this, [this]() {
            if (running && !paused) {
                executeCycle();
            }
        });
    }
}

void ScreenExecutor::executeInitPhase() {
    auto* ui = vm->getUI();

    if (!allocDone) {
        ui->blankScreen();
        if (screen.allocFunc) {
            executeBlock(&screen.allocFunc.value());
        }
        allocDone = true;
    }

    ui->setLineBaseRow(0);
    if (screen.initFunc) {
        executeBlock(&screen.initFunc.value());
    }

    cycleFirstVisibleLine = ui->getFirstVisibleLine();
}

void ScreenExecutor::executeLinePhase() {
    auto* ui = vm->getUI();
    const auto& lines = screen.lines;
    int visibleCount = ui->getVisibleLineCount();
    int firstVisible = cycleFirstVisibleLine;

    for (size_t i = 0; i < lines.size(); i++) {
        if (!running) return;

        bool inView = (visibleCount == 0) ||
                      (static_cast<int>(i) >= firstVisible &&
                       static_cast<int>(i) < firstVisible + visibleCount);
        if (!inView) continue;

        const auto& line = lines[i];
        int slot = static_cast<int>(i) - firstVisible;
        ui->setLineBaseRow((slot + 1) * LINE_HEIGHT);

        if (line.func) {
            executeBlock(&line.func.value());
            if (!running) return;
        }

        for (const auto& control : line.controls) {
            if (control.func) {
                executeBlock(&control.func.value());
                if (!running) return;
            }
        }
    }
}

void ScreenExecutor::executeBlock(const FunctionBlock* block) {
    vm->executeBlock(block, ctx);
}

} // namespace Inpa
