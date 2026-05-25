#pragma once

#include "ipo_types.h"
#include "vm.h"
#include "screen_executor.h"
#include <QObject>
#include <QTimer>
#include <memory>
#include <functional>

namespace Inpa {

// ============================================================================
// Main Scheduler - coordinates VM, screen executor, and menu actions
//
// Async design: no polling timer. The screen executor self-schedules its
// cycles. F-key handling stops the current screen, executes the menu item,
// and lets setscreen/setmenu create the next executor.
// ============================================================================
class MainScheduler : public QObject {
    Q_OBJECT

public:
    explicit MainScheduler(VM* vm, QObject* parent = nullptr);

    void start();
    void stop();

    // Screen management
    void switchToScreen(int screenId, bool cyclic);
    void switchToMenu(int menuHandle);

    // Key handling
    void handleFKey(int fkeyNum);

    VM* getVM() const { return vm; }
    ScreenExecutor* getScreenExecutor() const { return screenExec.get(); }

signals:
    void scriptStarted();
    void scriptExited();
    void screenChanged(int screenId);
    void menuChanged(int menuHandle);
    void error(const QString& message);

private slots:
    void onScriptExit();
    void onVMError(const QString& msg);

private:
    VM* vm;
    std::unique_ptr<ScreenExecutor> screenExec;

    int currentScreenId = -1;
    int currentMenuHandle = -1;
};

} // namespace Inpa
