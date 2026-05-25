#include "mainwindow.h"
#include <QCoreApplication>
#include <QApplication>
#include <QDebug>
#include <QShortcut>

namespace Inpa {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("INPA Qt Runtime");
    setMinimumSize(1000, 700);

    // Create central widget
    inpaWidget = new InpaWidget(this);
    setCentralWidget(inpaWidget);

    // Menu bar
    auto* fileMenu = menuBar()->addMenu("&File");

    auto* openAction = new QAction("&Open IPO...", this);
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::onOpenFile);
    fileMenu->addAction(openAction);

    auto* startAction = new QAction("&Start", this);
    startAction->setShortcut(QKeySequence("Ctrl+R"));
    connect(startAction, &QAction::triggered, this, &MainWindow::onStart);
    fileMenu->addAction(startAction);

    auto* stopAction = new QAction("S&top", this);
    stopAction->setShortcut(QKeySequence("Shift+F5"));
    connect(stopAction, &QAction::triggered, this, &MainWindow::onStop);
    fileMenu->addAction(stopAction);

    fileMenu->addSeparator();

    auto* exitAction = new QAction("E&xit", this);
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);
    fileMenu->addAction(exitAction);

    // Help menu
    auto* helpMenu = menuBar()->addMenu("&Help");
    auto* aboutAction = new QAction("&About", this);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::onAbout);
    helpMenu->addAction(aboutAction);

    // Toolbar
    auto* toolbar = addToolBar("Main");
    toolbar->addAction(openAction);
    toolbar->addAction(startAction);
    toolbar->addAction(stopAction);

    statusBar()->showMessage("Ready - Open an .IPO file to begin");

    // Install event filter to catch F-keys at application level
    qApp->installEventFilter(this);

    // Also register F-key shortcuts directly (most reliable method)
    for (int i = 1; i <= 10; i++) {
        auto* shortcut = new QShortcut(QKeySequence(Qt::Key_F1 + i - 1), this);
        shortcut->setContext(Qt::ApplicationShortcut);
        int fkey = i;
        connect(shortcut, &QShortcut::activated, this, [this, fkey]() {
            qDebug() << "[SHORTCUT] F" << fkey;
            inpaWidget->handleFKeyPress(fkey);
        });
    }
}

void MainWindow::onOpenFile() {
    QString filepath = QFileDialog::getOpenFileName(this,
        "Open IPO File", QString(), "IPO Files (*.ipo);;All Files (*)");
    if (!filepath.isEmpty()) {
        if (inpaWidget->loadIpoFile(filepath)) {
            statusBar()->showMessage(QString("Loaded: %1").arg(filepath));
        } else {
            statusBar()->showMessage("Failed to load file");
        }
    }
}

void MainWindow::onStart() {
    inpaWidget->start();
    statusBar()->showMessage("Running...");
}

void MainWindow::onStop() {
    inpaWidget->stop();
    statusBar()->showMessage("Stopped");
}

void MainWindow::onAbout() {
    QMessageBox::about(this, "About INPA Qt Runtime",
        "<h2>INPA Qt Runtime</h2>"
        "<p>A Qt/C++ implementation of the BMW INPA IPO bytecode interpreter.</p>"
        "<p>Supports:</p>"
        "<ul>"
        "<li>IPO file parsing (v1.x and v5.x formats)</li>"
        "<li>Full bytecode execution (17 opcodes, 18 ALU ops)</li>"
        "<li>Screen/Menu/State Machine execution</li>"
        "<li>Text-based display with cell grid</li>"
        "<li>F-key menu navigation</li>"
        "</ul>"
        "<p>Based on the inpax TypeScript reference implementation.</p>");
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event) {
    if (event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        int key = keyEvent->key();
        if (key >= Qt::Key_F1 && key <= Qt::Key_F10) {
            int fkey = key - Qt::Key_F1 + 1;
            qDebug() << "[EventFilter] F" << fkey << "pressed";
            inpaWidget->handleFKeyPress(fkey);
            return true;  // consume the event
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

} // namespace Inpa
