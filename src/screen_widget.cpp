#include "screen_widget.h"
#include <QFontDatabase>

namespace Inpa {

QColor ScreenWidget::getColor(int code) {
    switch (code) {
        case 0: return QColor(0, 0, 0);
        case 1: return QColor(128, 0, 0);
        case 2: return QColor(0, 128, 0);
        case 3: return QColor(128, 128, 0);
        case 4: return QColor(255, 0, 0);
        case 5: return QColor(128, 0, 128);
        case 6: return QColor(255, 128, 0);
        case 7: return QColor(192, 192, 192);
        case 8: return QColor(128, 128, 128);
        case 9: return QColor(255, 0, 255);
        case 10: return QColor(0, 255, 0);
        case 11: return QColor(0, 255, 255);
        case 12: return QColor(255, 255, 0);
        case 13: return QColor(255, 192, 203);
        case 14: return QColor(255, 255, 255);
        case 15: return QColor(0, 0, 128);
        default: return QColor(192, 192, 192);
    }
}

ScreenWidget::ScreenWidget(UIProvider* provider, QWidget* parent)
    : QWidget(parent)
    , uiProvider(provider)
{
    cellFont = QFont("Consolas", 10);
    if (!QFontDatabase::hasFamily("Consolas")) {
        cellFont = QFont("Courier New", 10);
    }
    setFixedSize(cellWidth * UIProvider::SCREEN_WIDTH + 4,
                 cellHeight * UIProvider::SCREEN_HEIGHT + 4);
    setStyleSheet("background-color: black;");
}

void ScreenWidget::refresh() {
    update();
}

void ScreenWidget::paintEvent(QPaintEvent* event) {
    (void)event;
    QPainter painter(this);
    painter.setFont(cellFont);

    const auto& buffer = uiProvider->getScreenBuffer();
    for (int row = 0; row < UIProvider::SCREEN_HEIGHT && row < static_cast<int>(buffer.size()); row++) {
        for (int col = 0; col < UIProvider::SCREEN_WIDTH && col < static_cast<int>(buffer[row].size()); col++) {
            drawCell(painter, row, col, buffer[row][col]);
        }
    }
}

void ScreenWidget::drawCell(QPainter& painter, int row, int col, const ScreenCell& cell) {
    int x = col * cellWidth + 2;
    int y = row * cellHeight + 2;

    QColor bg = getColor(cell.bgColor);
    QColor fg = getColor(cell.fgColor);

    // Draw background
    painter.fillRect(x, y, cellWidth, cellHeight, bg);

    // Draw character
    painter.setPen(fg);
    painter.drawText(x, y + cellHeight - 3, QString(cell.ch));
}

} // namespace Inpa
