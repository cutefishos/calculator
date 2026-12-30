// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "calculator.h"

#include "base/signal.h"
#include "ui/window.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>

class ExpressionField;
class HistoryView;
class Keypad;
class KeypadButton;

namespace cutefish::ui {
class AboutDialog;
class Menu;
struct KeyEvent;
}

// The calculator's window: the history and the expression above the keypad.
class CalculatorWindow
{
public:
    static constexpr double HeaderHeight = 40;
    static constexpr double Width = 280;
    static constexpr double ExpressionHeight = 40;
    enum class Mode { Basic, Scientific, Convert };

    // Fixed: the history's visible rows, the expression and the keypad at the width.
    static cutefish::ui::SizeF size(Mode mode = Mode::Basic);

    CalculatorWindow();
    ~CalculatorWindow();

    cutefish::ui::Window& window() { return m_window; }
    Calculator& calculator() { return m_calculator; }
    void setMode(Mode mode);
    Mode mode() const { return m_mode; }

    // What a keypad key does to the expression; Keypad::Backspace for the glyph key.
    void press(const std::string& key);
    // The displayed expression or the converted result, to the clipboard.
    void copy();
    // In Basic, plays the supported keys, skipping other characters. In the
    // other modes, the pasted expression replaces the current entry.
    void paste(const std::string& text);
    void pasteClipboard();
    void clearHistory();

    const std::string& expression() const;
    ExpressionField* expressionField() const;
    HistoryView* history() const;
    Keypad* keypad() const;

private:
    class Root;

    // A keyboard key holds its keypad key down until it is let go.
    bool keyPress(const cutefish::ui::KeyEvent& event);
    bool keyRelease(const cutefish::ui::KeyEvent& event);
    void releaseKeys();
    // After the expression or the history changed.
    void update();
    void updateConversion();
    void swapUnits();
    void setAngleUnit(Evaluator::AngleUnit unit);
    Calculator& activeCalculator();
    KeypadButton* visibleButton(const std::string& key) const;
    void buildMainMenu();
    void openAbout();
    void retranslate();

    Calculator m_calculator;
    Calculator m_conversion;
    Mode m_mode = Mode::Basic;
    Evaluator::AngleUnit m_angleUnit = Evaluator::AngleUnit::Degrees;
    bool m_hasOpenedConverter = false;
    std::optional<Decimal> m_converted;
    cutefish::ui::Window m_window;
    Root* m_root;
    std::unique_ptr<cutefish::ui::Menu> m_mainMenu;
    std::unique_ptr<cutefish::ui::AboutDialog> m_about;
    // The keypad keys held down from the keyboard, by the keyboard key.
    std::map<uint64_t, std::string> m_heldKeys;
    cutefish::base::Subscription m_languageChanged;
};
