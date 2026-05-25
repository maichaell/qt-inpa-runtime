#pragma once

#include "ipo_types.h"
#include <QObject>
#include <QString>
#include <QVector>
#include <QMap>
#include <optional>

namespace Inpa {

// ============================================================================
// Screen Cell
// ============================================================================
struct ScreenCell {
    QChar ch = ' ';
    int fgColor = 7;   // Default white
    int bgColor = 0;   // Default black
};

// ============================================================================
// Menu Item
// ============================================================================
struct MenuItem {
    int number = 0;
    QString text;
    bool enabled = true;
    bool repeat = false;
};

// ============================================================================
// Analog Value Display
// ============================================================================
struct AnalogValue {
    int row = 0;
    int col = 0;
    double value = 0.0;
    double min = 0.0;
    double max = 100.0;
    double minValid = 0.0;
    double maxValid = 100.0;
    QString format;
    bool isValid() const { return value >= minValid && value <= maxValid; }
};

// ============================================================================
// Digital Value Display
// ============================================================================
struct DigitalValue {
    int row = 0;
    int col = 0;
    bool value = false;
    QString trueText;
    QString falseText;
};

// ============================================================================
// Text Line
// ============================================================================
struct TextLine {
    int row = 0;
    int col = 0;
    QString text;
    int fgColor = 7;
    int bgColor = 0;
};

// ============================================================================
// UI Provider - Abstract base for all UI operations
// ============================================================================
class UIProvider : public QObject {
    Q_OBJECT

public:
    explicit UIProvider(QObject* parent = nullptr);

    // Screen management
    void setScreen(int handle, bool cyclic);
    void blankScreen();
    void setTitle(const QString& title);
    void setColor(int fg, int bg);

    // Text output
    void text(int row, int col, const QString& text);
    void textOut(const QString& text, int row, int col);
    void fTextOut(const QString& text, int row, int col, int fontSize, int fontAttr);
    void fTextClear(const QString& text, int row, int col, int textSize, int textAttr);
    void clearRect(int row, int col, int width, int height);

    // Data output
    void digitalOut(bool val, int row, int col, const QString& trueText, const QString& falseText);
    void analogOut(double val, int row, int col, double min, double max,
                   double minValid, double maxValid, const QString& format);
    void multiAnalogOut(double val, int row, int col, double min, double max,
                        double minValid, double maxValid, const QString& format, int mode);
    void hexDump(int row, int col, const QString& data, int len);

    // Menu
    void setMenu(int handle);
    void setMenuTitle(const QString& title);
    void setItem(int itemNum, const QString& text, bool enabled);
    void setItemRepeat(int itemNum, bool enabled);

    // Boxes
    void messageBox(const QString& title, const QString& text);
    void infoBox(const QString& title, const QString& text);

    // Pagination
    void setTotalLines(int count);
    void setLineBaseRow(int row);
    int getFirstVisibleLine() const { return firstVisibleLine; }
    int getVisibleLineCount() const { return visibleLineCount; }
    int getTotalLines() const { return totalLines; }
    void scrollLines(int delta);

    // Access current state
    int getScreenHandle() const { return screenHandle; }
    bool isScreenCyclic() const { return screenCyclic; }
    QString getTitle() const { return title; }
    QString getMenuTitle() const { return menuTitle; }
    int getMenuHandle() const { return menuHandle; }
    const QVector<MenuItem>& getMenuItems() const { return menuItems; }
    const QVector<TextLine>& getTextLines() const { return textLines; }
    const QVector<AnalogValue>& getAnalogValues() const { return analogValues; }
    const QVector<DigitalValue>& getDigitalValues() const { return digitalValues; }
    const QVector<QVector<ScreenCell>>& getScreenBuffer() const { return screenBuffer; }

    // Screen buffer dimensions
    static constexpr int SCREEN_WIDTH = 80;
    static constexpr int SCREEN_HEIGHT = 30;

signals:
    void screenChanged();
    void menuChanged();
    void needsRepaint();
    void showMessageBox(const QString& title, const QString& text);
    void showInfoBox(const QString& title, const QString& text);

protected:
    // Screen state
    int screenHandle = -1;
    bool screenCyclic = false;
    QString title;
    int fgColor = 7;
    int bgColor = 0;

    // Menu state
    int menuHandle = -1;
    QString menuTitle;
    QVector<MenuItem> menuItems;

    // Content
    QVector<TextLine> textLines;
    QVector<AnalogValue> analogValues;
    QVector<DigitalValue> digitalValues;

    // Cell grid buffer
    QVector<QVector<ScreenCell>> screenBuffer;
    int lineBaseRow = 0;

    // Pagination
    int firstVisibleLine = 0;
    int visibleLineCount = 0;
    int totalLines = 0;

    // Paint methods (overrideable)
    virtual void paintText(int row, int col, const QString& text, int fg, int bg);
    virtual void paintDigital(int row, int col, bool value, const QString& trueText,
                              const QString& falseText, int bg);
    virtual void paintAnalog(int row, int col, const QString& formatted, int fg, int bg);
    virtual void clearBufferRect(int row, int col, int width, int height);
    virtual void clearBufferAll();

    QString formatAnalogValue(double value, const QString& format);
};

} // namespace Inpa
