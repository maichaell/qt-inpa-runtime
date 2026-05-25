#pragma once

#include "ui_provider.h"
#include <QWidget>
#include <QKeyEvent>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>

namespace Inpa {

class VM;
class MainScheduler;
class ScreenWidget;

// ============================================================================
// INPA Screen Widget - Text-based display with menu bar
// ============================================================================
class InpaWidget : public QWidget {
    Q_OBJECT

public:
    explicit InpaWidget(QWidget* parent = nullptr);
    ~InpaWidget();

    // Load and run an IPO file
    bool loadIpoFile(const QString& filepath);
    bool loadIpoData(const QByteArray& data);

    // Control
    void start();
    void stop();
    void handleFKeyPress(int fkey);

    // Access
    VM* getVM() const { return vm; }
    MainScheduler* getScheduler() const { return scheduler; }

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void onScreenChanged();
    void onMenuChanged();
    void onNeedsRepaint();
    void onShowMessageBox(const QString& title, const QString& text);
    void onShowInfoBox(const QString& title, const QString& text);
    void onScriptExited();

private:
    void setupUI();
    bool initRuntime();
    void updateScreenDisplay();
    void updateMenuBar();

    // UI Components
    QVBoxLayout* mainLayout;
    QLabel* titleLabel;
    ScreenWidget* screenWidget;
    QHBoxLayout* menuBarLayout;
    QVector<QLabel*> menuLabels;
    QLabel* statusLabel;

    // Runtime
    std::unique_ptr<IpoFile> ipoFile;
    UIProvider* uiProvider = nullptr;
    VM* vm = nullptr;
    MainScheduler* scheduler = nullptr;

    // State
    bool running = false;
};

} // namespace Inpa
