#include "ui_provider.h"
#include <QDebug>
#include <cstdio>

namespace Inpa {

UIProvider::UIProvider(QObject* parent) : QObject(parent) {
    // Initialize screen buffer
    screenBuffer.resize(SCREEN_HEIGHT);
    for (int i = 0; i < SCREEN_HEIGHT; i++) {
        screenBuffer[i].resize(SCREEN_WIDTH);
    }
}

// ============================================================================
// Screen Management
// ============================================================================

void UIProvider::setScreen(int handle, bool cyclic) {
    screenHandle = handle;
    screenCyclic = cyclic;
    emit screenChanged();
}

void UIProvider::blankScreen() {
    textLines.clear();
    analogValues.clear();
    digitalValues.clear();
    clearBufferAll();
    emit needsRepaint();
}

void UIProvider::setTitle(const QString& newTitle) {
    title = newTitle;
    emit needsRepaint();
}

void UIProvider::setColor(int fg, int bg) {
    fgColor = fg;
    bgColor = bg;
}

// ============================================================================
// Text Output
// ============================================================================

void UIProvider::text(int row, int col, const QString& txt) {
    textOut(txt, row, col);
}

void UIProvider::textOut(const QString& txt, int row, int col) {
    TextLine line;
    line.row = row + lineBaseRow;
    line.col = col;
    line.text = txt;
    line.fgColor = fgColor;
    line.bgColor = bgColor;
    textLines.append(line);
    paintText(line.row, line.col, txt, fgColor, bgColor);
    emit needsRepaint();
}

void UIProvider::fTextOut(const QString& txt, int row, int col, int fontSize, int fontAttr) {
    // For text-only mode, ignore font size/attribute
    (void)fontSize;
    (void)fontAttr;
    textOut(txt, row, col);
}

void UIProvider::fTextClear(const QString& txt, int row, int col, int textSize, int textAttr) {
    (void)textSize;
    (void)textAttr;
    // Clear the area where this text would be
    clearBufferRect(row + lineBaseRow, col, txt.length(), 1);
    emit needsRepaint();
}

void UIProvider::clearRect(int row, int col, int width, int height) {
    clearBufferRect(row + lineBaseRow, col, width, height);
    emit needsRepaint();
}

// ============================================================================
// Data Output
// ============================================================================

void UIProvider::digitalOut(bool val, int row, int col,
                            const QString& trueText, const QString& falseText) {
    DigitalValue dv;
    dv.row = row + lineBaseRow;
    dv.col = col;
    dv.value = val;
    dv.trueText = trueText;
    dv.falseText = falseText;
    digitalValues.append(dv);
    paintDigital(dv.row, dv.col, val, trueText, falseText, bgColor);
    emit needsRepaint();
}

void UIProvider::analogOut(double val, int row, int col,
                           double min, double max,
                           double minValid, double maxValid,
                           const QString& format) {
    AnalogValue av;
    av.row = row + lineBaseRow;
    av.col = col;
    av.value = val;
    av.min = min;
    av.max = max;
    av.minValid = minValid;
    av.maxValid = maxValid;
    av.format = format;
    analogValues.append(av);

    QString formatted = formatAnalogValue(val, format);
    int fg = av.isValid() ? fgColor : 4;  // Red if invalid
    paintAnalog(av.row, av.col, formatted, fg, bgColor);
    emit needsRepaint();
}

void UIProvider::multiAnalogOut(double val, int row, int col,
                                double min, double max,
                                double minValid, double maxValid,
                                const QString& format, int mode) {
    (void)mode;
    analogOut(val, row, col, min, max, minValid, maxValid, format);
}

void UIProvider::hexDump(int row, int col, const QString& data, int len) {
    (void)len;
    QString hexStr;
    QByteArray bytes = data.toLatin1();
    for (int i = 0; i < bytes.size() && i < len; i++) {
        hexStr.append(QString::asprintf("%02X ", static_cast<unsigned char>(bytes[i])));
    }
    textOut(hexStr, row, col);
}

// ============================================================================
// Menu
// ============================================================================

void UIProvider::setMenu(int handle) {
    menuHandle = handle;
    menuItems.clear();
    emit menuChanged();
}

void UIProvider::setMenuTitle(const QString& newTitle) {
    menuTitle = newTitle;
    emit menuChanged();
}

void UIProvider::setItem(int itemNum, const QString& text, bool enabled) {
    // Remove existing item with same number
    for (int i = 0; i < menuItems.size(); i++) {
        if (menuItems[i].number == itemNum) {
            menuItems.remove(i);
            break;
        }
    }
    MenuItem item;
    item.number = itemNum;
    item.text = text;
    item.enabled = enabled;
    menuItems.append(item);
    emit menuChanged();
}

void UIProvider::setItemRepeat(int itemNum, bool enabled) {
    for (auto& item : menuItems) {
        if (item.number == itemNum) {
            item.repeat = enabled;
            break;
        }
    }
    emit menuChanged();
}

// ============================================================================
// Boxes
// ============================================================================

void UIProvider::messageBox(const QString& boxTitle, const QString& boxText) {
    emit showMessageBox(boxTitle, boxText);
}

void UIProvider::infoBox(const QString& boxTitle, const QString& boxText) {
    emit showInfoBox(boxTitle, boxText);
}

// ============================================================================
// Pagination
// ============================================================================

void UIProvider::setTotalLines(int count) {
    totalLines = count;
}

void UIProvider::setLineBaseRow(int row) {
    lineBaseRow = row;
}

void UIProvider::scrollLines(int delta) {
    firstVisibleLine += delta;
    if (firstVisibleLine < 0) firstVisibleLine = 0;
    if (firstVisibleLine >= totalLines) firstVisibleLine = totalLines - 1;
    emit needsRepaint();
}

// ============================================================================
// Buffer Painting
// ============================================================================

void UIProvider::paintText(int row, int col, const QString& txt, int fg, int bg) {
    if (row < 0 || row >= SCREEN_HEIGHT) return;
    for (int i = 0; i < txt.length() && col + i < SCREEN_WIDTH; i++) {
        if (col + i < 0) continue;
        screenBuffer[row][col + i].ch = txt[i];
        screenBuffer[row][col + i].fgColor = fg;
        screenBuffer[row][col + i].bgColor = bg;
    }
}

void UIProvider::paintDigital(int row, int col, bool value,
                              const QString& trueText, const QString& falseText, int bg) {
    QString txt = value ? trueText : falseText;
    int fg = value ? 2 : 1;  // Green for true, Red for false
    paintText(row, col, txt, fg, bg);
}

void UIProvider::paintAnalog(int row, int col, const QString& formatted, int fg, int bg) {
    paintText(row, col, formatted, fg, bg);
}

void UIProvider::clearBufferRect(int row, int col, int width, int height) {
    for (int r = row; r < row + height && r < SCREEN_HEIGHT; r++) {
        if (r < 0) continue;
        for (int c = col; c < col + width && c < SCREEN_WIDTH; c++) {
            if (c < 0) continue;
            screenBuffer[r][c].ch = ' ';
            screenBuffer[r][c].fgColor = 7;
            screenBuffer[r][c].bgColor = 0;
        }
    }
}

void UIProvider::clearBufferAll() {
    for (int r = 0; r < SCREEN_HEIGHT; r++) {
        for (int c = 0; c < SCREEN_WIDTH; c++) {
            screenBuffer[r][c].ch = ' ';
            screenBuffer[r][c].fgColor = 7;
            screenBuffer[r][c].bgColor = 0;
        }
    }
}

// ============================================================================
// Formatting
// ============================================================================

QString UIProvider::formatAnalogValue(double value, const QString& format) {
    if (format.isEmpty()) {
        return QString::number(value);
    }

    // Check for INPA bare spec like "4.2" (width.decimals)
    bool isBareSpec = true;
    int dotPos = -1;
    for (int i = 0; i < format.length(); i++) {
        QChar c = format[i];
        if (c == '.') {
            if (dotPos >= 0) { isBareSpec = false; break; }
            dotPos = i;
        } else if (!c.isDigit()) {
            isBareSpec = false;
            break;
        }
    }

    if (isBareSpec && dotPos > 0) {
        int width = format.left(dotPos).toInt();
        int decimals = format.mid(dotPos + 1).toInt();
        QString fmt = QString("%1.%2f").arg(width).arg(decimals);
        return QString::asprintf(fmt.toUtf8().constData(), value);
    }

    // C printf-style format
    if (format.contains('%')) {
        QByteArray fmt = format.toUtf8();
        char buf[64];
        std::snprintf(buf, sizeof(buf), fmt.constData(), value);
        return QString::fromUtf8(buf);
    }

    return QString::number(value);
}

} // namespace Inpa
