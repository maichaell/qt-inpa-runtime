#include "inpa_widget.h"
#include "screen_widget.h"
#include "ipo_parser.h"
#include "vm.h"
#include "main_scheduler.h"
#include <QPainter>
#include <QMessageBox>
#include <QDebug>
#include <QFile>
#include <QFileInfo>

namespace Inpa {

// ============================================================================
// Construction
// ============================================================================

InpaWidget::InpaWidget(QWidget* parent) : QWidget(parent) {
    setupUI();
    setFocusPolicy(Qt::StrongFocus);
}

InpaWidget::~InpaWidget() {
    stop();
}

void InpaWidget::setupUI() {
    setWindowTitle("INPA Runtime");
    setMinimumSize(900, 600);

    mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(2);
    mainLayout->setContentsMargins(4, 4, 4, 4);

    // Title bar
    titleLabel = new QLabel("INPA - No Script Loaded", this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("background-color: #000080; color: white; font-weight: bold; padding: 4px;");
    mainLayout->addWidget(titleLabel);

    // Screen area - placeholder, replaced when runtime starts
    screenWidget = nullptr;

    auto* screenContainer = new QFrame(this);
    screenContainer->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    screenContainer->setStyleSheet("background-color: black;");
    screenContainer->setMinimumHeight(200);
    mainLayout->addWidget(screenContainer, 1);

    // Menu bar (F-keys)
    auto* menuBarFrame = new QFrame(this);
    menuBarFrame->setFrameStyle(QFrame::Panel | QFrame::Raised);
    menuBarFrame->setStyleSheet("background-color: #c0c0c0;");
    menuBarLayout = new QHBoxLayout(menuBarFrame);
    menuBarLayout->setSpacing(4);
    menuBarLayout->setContentsMargins(4, 2, 4, 2);

    for (int i = 1; i <= 10; i++) {
        auto* label = new QLabel(QString("F%1").arg(i), menuBarFrame);
        label->setAlignment(Qt::AlignCenter);
        label->setFixedWidth(80);
        label->setStyleSheet("background-color: #808080; color: black; padding: 2px; border: 1px solid #404040;");
        menuBarLayout->addWidget(label);
        menuLabels.append(label);
    }

    menuBarLayout->addStretch();
    mainLayout->addWidget(menuBarFrame);

    // Status bar
    statusLabel = new QLabel("Ready - Open an .IPO file to begin", this);
    statusLabel->setStyleSheet("background-color: #c0c0c0; color: black; padding: 2px;");
    mainLayout->addWidget(statusLabel);
}

// ============================================================================
// File Loading
// ============================================================================

bool InpaWidget::loadIpoFile(const QString& filepath) {
    try {
        auto ipo = parseIpoFile(filepath.toStdString());
        ipoFile = std::make_unique<IpoFile>(std::move(ipo));
        if (!initRuntime()) return false;
        // Set base path to the directory containing the IPO file
        QFileInfo fi(filepath);
        vm->setBasePath(fi.absolutePath());
        return true;
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Error", QString("Failed to load IPO: %1").arg(e.what()));
        return false;
    }
}

bool InpaWidget::loadIpoData(const QByteArray& data) {
    try {
        std::vector<uint8_t> bytes(data.begin(), data.end());
        auto ipo = parseIpo(bytes);
        ipoFile = std::make_unique<IpoFile>(std::move(ipo));
        return initRuntime();
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Error", QString("Failed to load IPO: %1").arg(e.what()));
        return false;
    }
}

bool InpaWidget::initRuntime() {
    // Create UI provider
    uiProvider = new UIProvider(this);
    connect(uiProvider, &UIProvider::needsRepaint, this, &InpaWidget::onNeedsRepaint);
    connect(uiProvider, &UIProvider::screenChanged, this, &InpaWidget::onScreenChanged);
    connect(uiProvider, &UIProvider::menuChanged, this, &InpaWidget::onMenuChanged);
    connect(uiProvider, &UIProvider::showMessageBox, this, &InpaWidget::onShowMessageBox);
    connect(uiProvider, &UIProvider::showInfoBox, this, &InpaWidget::onShowInfoBox);

    // Create screen widget
    if (screenWidget) {
        screenWidget->deleteLater();
    }
    screenWidget = new ScreenWidget(uiProvider, this);

    // Replace placeholder in layout (find the black frame and replace it)
    QLayoutItem* item = mainLayout->itemAt(1);
    if (item && item->widget()) {
        item->widget()->deleteLater();
        mainLayout->removeItem(item);
    }
    mainLayout->insertWidget(1, screenWidget, 1);

    // Create VM
    vm = new VM(*ipoFile, uiProvider, this);
    vm->setParentWidget(this);

    // Create scheduler
    scheduler = new MainScheduler(vm, this);
    connect(scheduler, &MainScheduler::scriptExited, this, &InpaWidget::onScriptExited);

    // Set override for setscreen to handle screen switching
    vm->setSystemFunctionOverride(static_cast<uint8_t>(SystemFunction::setscreen),
        [this](ExecutionContext* ctx, VM* vm) {
            (void)vm;
            bool cyclic = ctx->popBool();
            auto handle = ctx->popRef();
            int screenId = handle.asInt();
            QMetaObject::invokeMethod(this, [this, screenId, cyclic]() {
                scheduler->switchToScreen(screenId, cyclic);
            }, Qt::QueuedConnection);
        });

    // Set override for setmenu
    vm->setSystemFunctionOverride(static_cast<uint8_t>(SystemFunction::setmenu),
        [this](ExecutionContext* ctx, VM* vm) {
            (void)vm;
            int handle = ctx->popInt();
            QMetaObject::invokeMethod(this, [this, handle]() {
                scheduler->switchToMenu(handle);
            }, Qt::QueuedConnection);
        });

    titleLabel->setText("INPA - Loaded");
    statusLabel->setText("Loaded - Press Start to run");
    return true;
}

// ============================================================================
// Control
// ============================================================================

void InpaWidget::start() {
    if (!vm || running) return;
    running = true;
    scheduler->start();
    statusLabel->setText("Running - F1-F10 for menu actions");
}

void InpaWidget::stop() {
    running = false;
    if (scheduler) {
        scheduler->stop();
    }
    statusLabel->setText("Stopped");
}

// ============================================================================
// Key Handling
// ============================================================================

void InpaWidget::keyPressEvent(QKeyEvent* event) {
    int fkey = 0;
    switch (event->key()) {
        case Qt::Key_F1: fkey = 1; break;
        case Qt::Key_F2: fkey = 2; break;
        case Qt::Key_F3: fkey = 3; break;
        case Qt::Key_F4: fkey = 4; break;
        case Qt::Key_F5: fkey = 5; break;
        case Qt::Key_F6: fkey = 6; break;
        case Qt::Key_F7: fkey = 7; break;
        case Qt::Key_F8: fkey = 8; break;
        case Qt::Key_F9: fkey = 9; break;
        case Qt::Key_F10: fkey = 10; break;
        default:
            QWidget::keyPressEvent(event);
            return;
    }

    if (scheduler && running) {
        qDebug() << "KeyPress: F" << fkey << "dispatching to scheduler";
        scheduler->handleFKey(fkey);
    } else {
        qDebug() << "KeyPress: F" << fkey << "NOT dispatched (scheduler="
                 << (scheduler != nullptr) << "running=" << running << ")";
    }
}

void InpaWidget::handleFKeyPress(int fkey) {
    if (scheduler && running) {
        qDebug() << "handleFKeyPress: F" << fkey;
        scheduler->handleFKey(fkey);
    } else {
        qDebug() << "handleFKeyPress: F" << fkey << "NOT dispatched (running=" << running << ")";
    }
}

// ============================================================================
// Slots
// ============================================================================

void InpaWidget::onScreenChanged() {
    updateScreenDisplay();
}

void InpaWidget::onMenuChanged() {
    updateMenuBar();
}

void InpaWidget::onNeedsRepaint() {
    if (screenWidget) {
        screenWidget->refresh();
    }
}

void InpaWidget::onShowMessageBox(const QString& title, const QString& text) {
    qDebug() << "[MESSAGEBOX]" << title << "|" << text;
    QMessageBox::information(this, title, text);
}

void InpaWidget::onShowInfoBox(const QString& title, const QString& text) {
    qDebug() << "[INFOBOX]" << title << "|" << text;
    statusLabel->setText(QString("INFO: %1").arg(title.left(60)));
}

void InpaWidget::onScriptExited() {
    running = false;
    statusLabel->setText("Script exited");
}

// ============================================================================
// Rendering
// ============================================================================

void InpaWidget::updateScreenDisplay() {
    if (!uiProvider) return;

    // Update title
    if (!uiProvider->getTitle().isEmpty()) {
        titleLabel->setText(QString("INPA - %1").arg(uiProvider->getTitle()));
    }

    if (screenWidget) {
        screenWidget->refresh();
    }
}

void InpaWidget::updateMenuBar() {
    if (!uiProvider) return;

    // Reset all menu labels
    for (int i = 0; i < menuLabels.size(); i++) {
        menuLabels[i]->setText(QString("F%1").arg(i + 1));
        menuLabels[i]->setStyleSheet(
            "background-color: #808080; color: #404040; padding: 2px; border: 1px solid #404040;");
    }

    // Update active items
    const auto& items = uiProvider->getMenuItems();
    for (const auto& item : items) {
        int idx = item.number - 1;
        if (idx >= 0 && idx < menuLabels.size()) {
            QString text = item.text.isEmpty() ? QString("F%1").arg(item.number) : item.text;
            menuLabels[idx]->setText(text);
            if (item.enabled) {
                menuLabels[idx]->setStyleSheet(
                    "background-color: #c0c0c0; color: black; padding: 2px; border: 1px solid white; font-weight: bold;");
            } else {
                menuLabels[idx]->setStyleSheet(
                    "background-color: #808080; color: #404040; padding: 2px; border: 1px solid #404040;");
            }
        }
    }
}

} // namespace Inpa
