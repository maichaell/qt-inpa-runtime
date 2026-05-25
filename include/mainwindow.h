#pragma once

#include <QMainWindow>
#include <QAction>
#include <QFileDialog>
#include <QMessageBox>
#include <QStatusBar>
#include <QMenuBar>
#include <QToolBar>
#include <QKeyEvent>
#include "inpa_widget.h"

namespace Inpa {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private slots:
    void onOpenFile();
    void onStart();
    void onStop();
    void onAbout();

private:
    InpaWidget* inpaWidget;
};

} // namespace Inpa
