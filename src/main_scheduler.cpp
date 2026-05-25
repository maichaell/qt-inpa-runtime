#include "main_scheduler.h"
#include "ui_provider.h"
#include <QDebug>

namespace Inpa {

MainScheduler::MainScheduler(VM* vmPtr, QObject* parent)
    : QObject(parent)
    , vm(vmPtr)
{
    connect(vm, &VM::scriptExit, this, &MainScheduler::onScriptExit);
    connect(vm, &VM::error, this, &MainScheduler::onVMError);
}

void MainScheduler::start() {
    emit scriptStarted();

    // Run inpainit synchronously — it sets up menu/screen via overrides
    // which queue switchToMenu/switchToScreen to fire after we return
    vm->run();
}

void MainScheduler::stop() {
    if (screenExec) {
        screenExec->stop();
        screenExec.reset();
    }
}

void MainScheduler::switchToScreen(int screenId, bool cyclic) {
    qDebug() << "[Scheduler] switchToScreen id=" << screenId << "cyclic=" << cyclic;

    // Stop current screen executor
    if (screenExec) {
        screenExec->stop();
        screenExec.reset();
    }

    currentScreenId = screenId;

    // Find the screen block and create a new executor
    auto it = vm->getIpo().screens.find(screenId);
    if (it != vm->getIpo().screens.end()) {
        screenExec = std::make_unique<ScreenExecutor>(
            it->second, vm, vm->getGlobalContext(), this);
        screenExec->start(cyclic);
        emit screenChanged(screenId);
    } else {
        qDebug() << "[Scheduler] Screen not found:" << screenId;
    }
}

void MainScheduler::switchToMenu(int menuHandle) {
    qDebug() << "[Scheduler] switchToMenu handle=" << menuHandle;

    currentMenuHandle = menuHandle;

    auto it = vm->getIpo().menus.find(menuHandle);
    if (it != vm->getIpo().menus.end()) {
        auto* ui = vm->getUI();
        ui->setMenu(menuHandle);

        // Populate F-key bar labels from menu item definitions
        for (const auto& item : it->second.items) {
            int fkey = static_cast<int>(item.header.flags);
            QString label = QString::fromStdString(item.header.arg1);
            if (fkey > 0 && !label.isEmpty()) {
                ui->setItem(fkey, label, true);
            }
        }

        // Execute INIT block if present
        if (it->second.func) {
            vm->executeBlock(&it->second.func.value(), vm->getGlobalContext());
        }

        emit menuChanged(menuHandle);
    } else {
        qDebug() << "[Scheduler] Menu not found:" << menuHandle;
    }
}

void MainScheduler::handleFKey(int fkeyNum) {
    qDebug() << "[Scheduler] handleFKey:" << fkeyNum
             << "menuHandle=" << currentMenuHandle;

    if (currentMenuHandle < 0) return;

    auto it = vm->getIpo().menus.find(currentMenuHandle);
    if (it == vm->getIpo().menus.end()) return;

    // Find the menu item matching this F-key (stored in header.flags)
    for (const auto& item : it->second.items) {
        int itemFKey = static_cast<int>(item.header.flags);
        if (itemFKey == fkeyNum && item.func) {
            qDebug() << "  Executing F" << fkeyNum << "->"
                     << QString::fromStdString(item.header.arg1);

            // 1. Stop the current screen (cancels pending cycles)
            if (screenExec) {
                screenExec->stop();
                screenExec.reset();
            }

            // 2. Execute the menu item action
            //    This typically calls setscreen/setmenu which will
            //    create a new screen executor via the queued overrides
            auto* ctx = vm->getGlobalContext();
            size_t savedStack = ctx->stackSize();
            vm->executeBlock(&item.func.value(), ctx);

            // Clean up any stack residue from the menu item
            while (ctx->stackSize() > savedStack) {
                ctx->pop();
            }
            return;
        }
    }
    qDebug() << "  No item for F" << fkeyNum;
}

void MainScheduler::onScriptExit() {
    if (screenExec) {
        screenExec->stop();
        screenExec.reset();
    }
    emit scriptExited();
}

void MainScheduler::onVMError(const QString& msg) {
    emit error(msg);
}

} // namespace Inpa
