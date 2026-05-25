#pragma once

#include "ui_provider.h"
#include <QWidget>
#include <QPainter>

namespace Inpa {

// ============================================================================
// ScreenWidget - Custom paint widget for INPA cell grid display
// Replaces 80x30 QLabel grid with a single efficient paint surface
// ============================================================================
class ScreenWidget : public QWidget {
    Q_OBJECT

public:
    explicit ScreenWidget(UIProvider* provider, QWidget* parent = nullptr);

    void refresh();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    UIProvider* uiProvider;
    QFont cellFont;
    int cellWidth = 9;
    int cellHeight = 16;

    void drawCell(QPainter& painter, int row, int col, const ScreenCell& cell);
    static QColor getColor(int code);
};

} // namespace Inpa
