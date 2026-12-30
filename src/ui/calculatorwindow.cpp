// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "calculatorwindow.h"

#include "colors.h"
#include "conversionview.h"
#include "expressionfield.h"
#include "historyview.h"
#include "keypad.h"

#include "base/i18n.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/combo_box.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/theme.h"
#include "ui/window_header.h"

#include <algorithm>
#include <cmath>

using namespace cutefish::ui;
using cutefish::i18n::tr;

static constexpr double kScientificWidth = 625;
static constexpr double kConversionWidth = 328;
static constexpr double kStatusHeight = 22;

// The keypad key a keyboard key stands for; empty for none.
static std::string keypadKey(const KeyEvent& event, CalculatorWindow::Mode mode)
{
    if (event.modifiers & (ControlModifier | AltModifier | SuperModifier))
        return {};
    switch (event.key) {
    case key::Return:
    case key::KeypadEnter:
        return "=";
    case key::BackSpace:
        return Keypad::Backspace;
    case key::Escape:
    case key::Delete:
        return Keypad::Clear;
    default:
        break;
    }
    const std::string& text = event.text;
    if (text.size() == 1 && text[0] >= '0' && text[0] <= '9')
        return text;
    if (text == "." || text == ",")
        return ".";
    if (text == "*" || text == "x" || text == "X")
        return "×";
    if (text == "/")
        return "÷";
    if (text == "-")
        return "−";
    if (text == "+" || text == "%" || text == "=")
        return text;
    if (mode != CalculatorWindow::Mode::Basic) {
        if (text == "E" || (text == "e" && mode == CalculatorWindow::Mode::Convert))
            return "EE";
        if (text == "e")
            return "e";
        if (text == "(" || text == ")" || text == "^" || text == "!" || text == "±")
            return text;
    }
    return {};
}

class HeaderContent : public View
{
public:
    HeaderContent() : mode(addChild<ComboBox>()) { mode->setName("calculator:mode"); }

    ComboBox* mode;

protected:
    void layout() override
    {
        const double margin = Theme::current().largeSpacing;
        const double width = std::clamp(geometry().width - margin, 0.0, std::max(118.0, mode->sizeHint().width));
        mode->setGeometry({geometry().width - width - margin, 5, width, geometry().height - 10});
    }
};

class CalculatorWindow::Root : public View
{
public:
    Root()
        : header(addChild<WindowHeader>(HeaderHeight))
        , modePicker(header->setContent<HeaderContent>()->mode)
        , history(addChild<HistoryView>())
        , conversion(addChild<ConversionView>())
        , expression(addChild<ExpressionField>())
        , status(addChild<Label>())
        , science(addChild<Keypad>(Keypad::Layout::Scientific))
        , keypad(addChild<Keypad>())
    {
        header->setMaximizeEnabled(false);
        header->setButtonsCentered(true);
        conversion->setVisible(false);
        science->setVisible(false);
        status->setName("calculator:status");
        status->setTextAlignment(Label::TextAlignment::Right);
        status->setVerticallyCentered(true);
        status->setVisible(false);
    }

    bool acceptsPointer() const override { return false; }
    bool acceptsFocus() const override { return true; }

    std::function<bool(const KeyEvent&)> onKeyPress;
    std::function<bool(const KeyEvent&)> onKeyRelease;

    WindowHeader* header;
    ComboBox* modePicker;
    HistoryView* history;
    ConversionView* conversion;
    ExpressionField* expression;
    Label* status;
    Keypad* science;
    Keypad* keypad;
    Mode mode = Mode::Basic;

protected:
    bool keyPress(const KeyEvent& event) override { return onKeyPress && onKeyPress(event); }
    bool keyRelease(const KeyEvent& event) override { return onKeyRelease && onKeyRelease(event); }

    void layout() override
    {
        const double width = geometry().width;
        const double height = std::max(0.0, geometry().height - HeaderHeight);
        const double keys = std::min(height, Keypad::fittingHeight(Width));
        const double display = height - keys;
        header->setGeometry({0, 0, width, HeaderHeight});
        const double margin = Theme::current().largeSpacing;
        if (mode == Mode::Convert) {
            conversion->setGeometry({0, HeaderHeight, width, display});
        } else {
            const double statusHeight = status->isVisible() ? kStatusHeight : 0;
            const double historyHeight = std::max(0.0, display - ExpressionHeight - statusHeight);
            history->setGeometry({0, HeaderHeight, width, historyHeight});
            status->setGeometry({margin, HeaderHeight + historyHeight, width - 2 * margin, statusHeight});
            expression->setGeometry({0, HeaderHeight + display - ExpressionHeight, width, ExpressionHeight});
        }
        if (mode == Mode::Scientific) {
            science->setGeometry({0, HeaderHeight + display, width - Width, keys});
            keypad->setGeometry({width - Width, HeaderHeight + display, Width, keys});
        } else {
            keypad->setGeometry({(width - Width) / 2, HeaderHeight + display, Width, keys});
        }

        if (Window* window = this->window())
            window->setBackgroundBlur(localRect(), Theme::current().windowRadius);
    }
};

SizeF CalculatorWindow::size(Mode mode)
{
    const double history = HistoryView::VisibleRows * HistoryView::rowHeight();
    const double keys = Keypad::fittingHeight(Width);
    if (mode == Mode::Convert)
        return {kConversionWidth, std::ceil(HeaderHeight + ConversionView::Height + keys)};
    return {mode == Mode::Scientific ? kScientificWidth : Width, std::ceil(HeaderHeight + history + ExpressionHeight + keys)};
}

CalculatorWindow::CalculatorWindow()
{
    const SizeF size = CalculatorWindow::size();
    m_window.resize(size);
    m_window.setMinimumSize(size);
    m_window.setMaximumSize(size);
    m_window.setUserResizable(false);
    m_window.setBackgroundColor(CalculatorColor::WindowBackground);
    auto root = std::make_unique<Root>();
    m_root = root.get();
    m_window.setContentView(std::move(root));

    m_root->keypad->onPressed = [this](const std::string& key) { press(key); };
    m_root->science->onPressed = [this](const std::string& key) { press(key); };
    m_root->modePicker->onActivated = [this](int index) { setMode(Mode(index)); };
    m_root->conversion->onUnitsChanged = [this] {
        updateConversion();
        m_root->setFocus();
    };
    m_root->conversion->onSwap = [this] { swapUnits(); };
    m_conversion.setScientificKeys(true);
    m_root->onKeyPress = [this](const KeyEvent& event) { return keyPress(event); };
    m_root->onKeyRelease = [this](const KeyEvent& event) { return keyRelease(event); };
    // A key let go in another window never comes back as a release here.
    m_window.onActiveChanged = [this] {
        if (!m_window.isActive())
            releaseKeys();
    };
    m_root->setFocus();

    // The main menu's key equivalents.
    m_window.addShortcut(ControlModifier, key::letter('q'), [] { Application::instance()->quit(); });
    m_window.addShortcut(ControlModifier, key::letter('c'), [this] { copy(); });
    m_window.addShortcut(ControlModifier, key::letter('v'), [this] { pasteClipboard(); });
    m_window.addShortcut(ControlModifier, '1', [this] { setMode(Mode::Basic); });
    m_window.addShortcut(ControlModifier, '2', [this] { setMode(Mode::Scientific); });
    m_window.addShortcut(ControlModifier, '3', [this] { setMode(Mode::Convert); });

    retranslate();
    m_languageChanged = Application::instance()->languageChanged.connect([this] { retranslate(); });
}

CalculatorWindow::~CalculatorWindow() = default;

void CalculatorWindow::setMode(Mode mode)
{
    releaseKeys();
    if (mode == Mode::Convert && !m_hasOpenedConverter) {
        m_hasOpenedConverter = true;
        if (const auto input = m_calculator.preview(); input.value)
            m_conversion.setValue(*input.value);
    }
    m_mode = mode;
    m_calculator.setScientificKeys(mode == Mode::Scientific);
    m_root->mode = mode;
    m_root->modePicker->setCurrentIndex(int(mode));
    m_root->science->setVisible(mode == Mode::Scientific);
    m_root->conversion->setVisible(mode == Mode::Convert);
    m_root->expression->setVisible(mode != Mode::Convert);
    m_root->history->setVisible(mode != Mode::Convert);
    m_root->keypad->setConversionMode(mode == Mode::Convert);
    const SizeF newSize = size(mode);
    m_window.setMinimumSize({});
    m_window.setMaximumSize(newSize);
    m_window.setMinimumSize(newSize);
    m_window.resize(newSize);
    m_root->requestLayout();
    m_root->setFocus();
    update();
}

Calculator& CalculatorWindow::activeCalculator()
{
    return m_mode == Mode::Convert ? m_conversion : m_calculator;
}

const std::string& CalculatorWindow::expression() const
{
    return expressionField()->text();
}

ExpressionField* CalculatorWindow::expressionField() const
{
    return m_mode == Mode::Convert ? m_root->conversion->input() : m_root->expression;
}

HistoryView* CalculatorWindow::history() const
{
    return m_root->history;
}

Keypad* CalculatorWindow::keypad() const
{
    return m_root->keypad;
}

void CalculatorWindow::press(const std::string& key)
{
    if (key == "ANGLE") {
        setAngleUnit(m_angleUnit == Evaluator::AngleUnit::Degrees ? Evaluator::AngleUnit::Radians
                                                                : Evaluator::AngleUnit::Degrees);
    } else {
        activeCalculator().press(key);
        if (m_mode == Mode::Convert && key == "=")
            m_conversion.clearHistory();
    }
    update();
    // A click on the keypad keeps the keyboard here.
    m_root->setFocus();
}

void CalculatorWindow::copy()
{
    if (m_mode == Mode::Convert) {
        if (m_converted)
            Clipboard::setText(Calculator::formatCompact(*m_converted));
    } else if (!m_calculator.expression().empty()) {
        Clipboard::setText(m_calculator.expression());
    }
}

void CalculatorWindow::paste(const std::string& text)
{
    if (m_mode != Mode::Basic) {
        activeCalculator().pasteExpression(text);
        update();
        return;
    }
    for (size_t i = 0; i < text.size();) {
        size_t length = 1;
        const auto lead = static_cast<unsigned char>(text[i]);
        if (lead >= 0xf0)
            length = 4;
        else if (lead >= 0xe0)
            length = 3;
        else if (lead >= 0xc0)
            length = 2;
        const std::string character = text.substr(i, length);
        i += length;
        std::string key;
        if (character.size() == 1 && character[0] >= '0' && character[0] <= '9')
            key = character;
        else if (character == ".")
            key = ".";
        else if (character == "+")
            key = "+";
        else if (character == "-" || character == "−")
            key = "−";
        else if (character == "*" || character == "x" || character == "X" || character == "×")
            key = "×";
        else if (character == "/" || character == "÷")
            key = "÷";
        else if (character == "%")
            key = "%";
        if (!key.empty())
            m_calculator.press(key);
    }
    update();
}

void CalculatorWindow::pasteClipboard()
{
    Clipboard::requestText([this](std::string text) { paste(text); });
}

void CalculatorWindow::clearHistory()
{
    m_calculator.clearHistory();
    update();
}

void CalculatorWindow::update()
{
    const Calculator& calculator = activeCalculator();
    const std::string& expression = calculator.expression();
    expressionField()->setText(m_mode == Mode::Convert && expression.empty() ? "0" : expression);
    if (m_root->history->count() != m_calculator.history().size())
        m_root->history->setEntries(m_calculator.history());
    // C clears the expression; AC, on an empty one, the history.
    m_root->keypad->button(Keypad::Clear)->setText(expression.empty() ? "AC" : "C");
    if (m_mode == Mode::Convert)
        updateConversion();
    const char* status = "";
    switch (calculator.lastResult().error) {
    case Evaluator::Error::Syntax:
        status = tr("Check the expression");
        break;
    case Evaluator::Error::DivisionByZero:
        status = tr("Cannot divide by zero");
        break;
    case Evaluator::Error::Domain:
        status = tr("Undefined for this value");
        break;
    case Evaluator::Error::Overflow:
        status = tr("Result is out of range");
        break;
    case Evaluator::Error::None:
    case Evaluator::Error::Empty:
        break;
    }
    m_root->status->setVisible(m_mode != Mode::Convert && *status != '\0');
    if (m_mode == Mode::Convert)
        m_root->conversion->setError(status);
    else
        m_root->status->setText(status);
    m_root->requestLayout();
}

void CalculatorWindow::updateConversion()
{
    const auto input = m_conversion.expression().empty() ? std::optional<Decimal>(Decimal()) : m_conversion.preview().value;
    m_converted.reset();
    if (input)
        m_converted = units::convert(*input, m_root->conversion->from(), m_root->conversion->to());
    m_root->conversion->setResult(m_converted ? Calculator::formatCompact(*m_converted) : std::string());
}

void CalculatorWindow::swapUnits()
{
    if (!m_converted)
        return;
    m_root->conversion->swapUnits();
    m_conversion.setValue(*m_converted);
    update();
    m_root->setFocus();
}

void CalculatorWindow::setAngleUnit(Evaluator::AngleUnit unit)
{
    m_angleUnit = unit;
    m_calculator.setAngleUnit(unit);
    m_conversion.setAngleUnit(unit);
    m_root->science->button("ANGLE")->setText(unit == Evaluator::AngleUnit::Degrees ? tr("Deg") : tr("Rad"));
    if (m_mode == Mode::Convert)
        updateConversion();
}

KeypadButton* CalculatorWindow::visibleButton(const std::string& key) const
{
    if (m_mode == Mode::Scientific) {
        if (auto* button = m_root->science->button(key))
            return button;
    }
    return m_root->keypad->button(key);
}

// The physical key when known, so the release finds the press under any layout or modifier.
static uint64_t heldKeyId(const KeyEvent& event)
{
    return event.keycode ? event.keycode : (uint64_t(1) << 32) | event.key;
}

bool CalculatorWindow::keyPress(const KeyEvent& event)
{
    const uint64_t id = heldKeyId(event);
    if (event.repeat) {
        // Only a held backspace repeats; the other keys count once.
        const auto held = m_heldKeys.find(id);
        if (held == m_heldKeys.end())
            return false;
        if (held->second == Keypad::Backspace)
            press(held->second);
        return true;
    }
    const std::string key = keypadKey(event, m_mode);
    if (key.empty())
        return false;
    m_heldKeys[id] = key;
    if (KeypadButton* button = visibleButton(key))
        button->setKeyDown(true);
    press(key);
    return true;
}

bool CalculatorWindow::keyRelease(const KeyEvent& event)
{
    const auto held = m_heldKeys.find(heldKeyId(event));
    if (held == m_heldKeys.end())
        return false;
    const std::string key = held->second;
    m_heldKeys.erase(held);
    // Another keyboard key may still hold the same button, as Return and the keypad's Enter do.
    for (const auto& [id, other] : m_heldKeys) {
        if (other == key)
            return true;
    }
    if (KeypadButton* button = visibleButton(key))
        button->setKeyDown(false);
    return true;
}

void CalculatorWindow::releaseKeys()
{
    for (const auto& [id, key] : m_heldKeys) {
        if (KeypadButton* button = visibleButton(key))
            button->setKeyDown(false);
    }
    m_heldKeys.clear();
}

void CalculatorWindow::buildMainMenu()
{
    m_window.setMainMenu(nullptr);
    m_mainMenu = std::make_unique<Menu>();

    Menu* application = m_mainMenu->addSubmenu(tr("Calculator"));
    application->setRole(MenuRole::Application);
    application->addItem(tr("About Calculator"), [this] { openAbout(); });
    application->addSeparator();
    application->addItem(tr("Hide Calculator"), [this] { m_window.hideApplication(); });
    application->addSeparator();
    const size_t quit = application->addItem(tr("Quit Calculator"), [] { Application::instance()->quit(); });
    application->setItemKeyEquivalent(quit, "q", ControlModifier);

    Menu* edit = m_mainMenu->addSubmenu(tr("Edit"));
    const size_t copyRow = edit->addItem(tr("Copy"), [this] { copy(); });
    edit->setItemKeyEquivalent(copyRow, "c", ControlModifier);
    const size_t pasteRow = edit->addItem(tr("Paste"), [this] { pasteClipboard(); });
    edit->setItemKeyEquivalent(pasteRow, "v", ControlModifier);
    edit->addSeparator();
    const size_t clearRow = edit->addItem(tr("Clear History"), [this] { clearHistory(); });
    edit->onAboutToShow = [this, edit, copyRow, pasteRow, clearRow] {
        edit->setItemEnabled(copyRow, m_mode == Mode::Convert ? m_converted.has_value()
                                                              : !m_calculator.expression().empty());
        edit->setItemEnabled(pasteRow, Clipboard::hasText());
        edit->setItemEnabled(clearRow, !m_calculator.history().empty());
    };

    Menu* view = m_mainMenu->addSubmenu(tr("View"));
    const size_t basic = view->addItem(tr("Basic"), [this] { setMode(Mode::Basic); });
    const size_t scientific = view->addItem(tr("Scientific"), [this] { setMode(Mode::Scientific); });
    const size_t convert = view->addItem(tr("Convert"), [this] { setMode(Mode::Convert); });
    view->setItemKeyEquivalent(basic, "1", ControlModifier);
    view->setItemKeyEquivalent(scientific, "2", ControlModifier);
    view->setItemKeyEquivalent(convert, "3", ControlModifier);
    view->addSeparator();
    Menu* angles = view->addSubmenu(tr("Angle Unit"));
    const size_t degrees = angles->addItem(tr("Degrees"), [this] { setAngleUnit(Evaluator::AngleUnit::Degrees); });
    const size_t radians = angles->addItem(tr("Radians"), [this] { setAngleUnit(Evaluator::AngleUnit::Radians); });
    view->onAboutToShow = [this, view, basic, scientific, convert] {
        view->setItemChecked(basic, m_mode == Mode::Basic);
        view->setItemChecked(scientific, m_mode == Mode::Scientific);
        view->setItemChecked(convert, m_mode == Mode::Convert);
    };
    angles->onAboutToShow = [this, angles, degrees, radians] {
        angles->setItemChecked(degrees, m_angleUnit == Evaluator::AngleUnit::Degrees);
        angles->setItemChecked(radians, m_angleUnit == Evaluator::AngleUnit::Radians);
    };

    Menu* windowMenu = m_mainMenu->addSubmenu(tr("Window"));
    windowMenu->setRole(MenuRole::Windows);
    windowMenu->addItem(tr("Minimize"), [this] { m_window.minimize(); });

    m_window.setMainMenu(m_mainMenu.get());
}

void CalculatorWindow::openAbout()
{
    if (!m_about) {
        m_about = std::make_unique<AboutDialog>(&m_window);
        m_about->setName(tr("Calculator"));
        m_about->setDescription(tr("Basic and scientific calculations and unit conversions"));
        m_about->setIconSource("accessories-calculator");
    }
    m_about->show();
}

// The menu and an open About dialog are made again in the new language.
void CalculatorWindow::retranslate()
{
    m_window.setTitle(tr("Calculator"));
    m_root->modePicker->setItems({tr("Basic"), tr("Scientific"), tr("Convert")});
    m_root->modePicker->setCurrentIndex(int(m_mode));
    m_root->modePicker->setToolTip(tr("Calculator Mode"));
    m_root->keypad->retranslate();
    m_root->science->retranslate();
    m_root->conversion->retranslate();
    setAngleUnit(m_angleUnit);
    buildMainMenu();
    update();
    const bool about = m_about && m_about->isShown();
    m_about.reset();
    if (about)
        openAbout();
}
