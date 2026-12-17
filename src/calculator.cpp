// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "calculator.h"

#include <initializer_list>

namespace {

constexpr std::string_view kOperators[] = {"+", "−", "×", "÷", "-", "*", "/", "^"};
constexpr std::string_view kFunctions[] = {
    "sqrt", "cbrt", "inv", "pow10", "exp", "sin", "cos", "tan", "asin", "acos", "atan", "abs", "ln", "log",
};

bool isContinuationByte(char c)
{
    return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
}

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

std::string_view ending(std::string_view text, std::initializer_list<std::string_view> choices)
{
    for (const std::string_view choice : choices) {
        if (text.ends_with(choice))
            return choice;
    }
    return {};
}

std::string_view trailingOperator(std::string_view text)
{
    for (const std::string_view op : kOperators) {
        if (text.ends_with(op))
            return op;
    }
    return {};
}

size_t digitsStart(std::string_view text)
{
    size_t start = text.size();
    while (start > 0 && (isDigit(text[start - 1]) || text[start - 1] == '.'))
        --start;
    return start;
}

// The mantissa and any exponent being entered, starting after the unary sign.
size_t numberStart(std::string_view text)
{
    const size_t digits = digitsStart(text);
    size_t mark = digits;
    if (mark && (text[mark - 1] == '+' || text[mark - 1] == '-'))
        --mark;
    if (mark > 1 && (text[mark - 1] == 'E' || text[mark - 1] == 'e')) {
        const std::string_view mantissa = text.substr(0, mark - 1);
        const size_t start = digitsStart(mantissa);
        if (start != mantissa.size())
            return start;
    }
    return digits;
}

bool isNameChar(char c)
{
    return (c >= 'a' && c <= 'z') || isDigit(c);
}

size_t nameStart(std::string_view text)
{
    size_t start = text.size();
    while (start > 0 && isNameChar(text[start - 1]))
        --start;
    return start < text.size() && !isDigit(text[start]) ? start : text.size();
}

bool isUnaryPosition(std::string_view text)
{
    return text.empty() || text.ends_with("(") || !trailingOperator(text).empty();
}

// The most recent value, including its function, grouping, postfixes and unary sign.
size_t operandStart(std::string_view text)
{
    const size_t end = text.size();
    for (std::string_view postfix = ending(text, {"%", "!", "²", "³"}); !postfix.empty();
         postfix = ending(text, {"%", "!", "²", "³"}))
        text.remove_suffix(postfix.size());
    size_t start = numberStart(text);
    if (text.ends_with(")")) {
        int open = 1;
        start = text.size() - 1;
        while (start > 0 && open) {
            const char ch = text[--start];
            if (ch == ')')
                ++open;
            else if (ch == '(')
                --open;
        }
        start = nameStart(text.substr(0, start));
    } else if (const std::string_view constant = ending(text, {"π", "ans", "pi", "e"});
               !constant.empty() && start == text.size()) {
        start -= constant.size();
    }
    if (start == text.size())
        return end;
    const std::string_view before = text.substr(0, start);
    const std::string_view sign = ending(before, {"−", "-", "+"});
    if (!sign.empty()) {
        const std::string_view first = before.substr(0, before.size() - sign.size());
        if (isUnaryPosition(first))
            start -= sign.size();
    }
    return start;
}

int openGroups(std::string_view text)
{
    int open = 0;
    for (const char ch : text) {
        if (ch == '(')
            ++open;
        else if (ch == ')')
            --open;
    }
    return open;
}

std::string completeGroups(std::string text)
{
    const int open = openGroups(text);
    if (open > 0)
        text.append(size_t(open), ')');
    return text;
}

} // namespace

void Calculator::insert(size_t position, std::string_view text)
{
    m_expression.insert(position, text);
    if (m_answerOffset && position <= *m_answerOffset)
        *m_answerOffset += text.size();
    else if (m_answerOffset && position < *m_answerOffset + m_shownResult.size())
        m_answerOffset.reset();
}

void Calculator::erase(size_t position, size_t length)
{
    m_expression.erase(position, length);
    if (m_answerOffset && position + length <= *m_answerOffset)
        *m_answerOffset -= length;
    else if (m_answerOffset && position < *m_answerOffset + m_shownResult.size())
        m_answerOffset.reset();
}

void Calculator::press(std::string_view key)
{
    if (key == "=" && m_showingResult)
        return;
    m_lastResult = {};
    if (key == Clear) {
        if (m_expression.empty())
            clearHistory();
        m_expression.clear();
        m_answerOffset.reset();
        m_showingResult = false;
        return;
    }
    if (key == Backspace) {
        size_t end = backspace(m_expression).size();
        if (m_expression.ends_with("("))
            end = nameStart(std::string_view(m_expression).substr(0, end));
        erase(end, m_expression.size() - end);
        m_showingResult = false;
        return;
    }
    if (key == "=") {
        if (m_expression.empty())
            return;
        m_lastResult = evaluateEntry(m_evaluator);
        if (!m_lastResult.value)
            return;
        const std::string source = completeGroups(m_expression);
        const Decimal answer = *m_lastResult.value;
        setValue(answer);
        if (source != m_expression)
            m_history.push_back(source + " = " + m_expression);
        return;
    }
    if (key == "±" && m_showingResult) {
        setValue(-m_evaluator.ans());
        return;
    }

    const bool numberKey = key == "." || key == "00" || (key.size() == 1 && isDigit(key[0]));
    if (m_showingResult && (numberKey || key == "(" || key == "π" || key == "e")) {
        m_expression.clear();
        m_answerOffset.reset();
    }
    m_showingResult = false;

    const std::string_view text = m_expression;
    const size_t start = numberStart(text);
    const std::string_view number = text.substr(start);
    const bool exponent = number.find_first_of("eE") != std::string_view::npos;
    const bool exponentSign = exponent && !number.empty() && (number.back() == 'e' || number.back() == 'E');
    const bool pendingExponent = exponentSign || (exponent && (number.back() == '+' || number.back() == '-'));
    const std::string_view op = trailingOperator(text);

    if (key == "EE") {
        if (!number.empty() && !exponent && !number.ends_with(".")) {
            m_expression += "E";
            m_answerOffset.reset();
        }
        return;
    }
    if (!trailingOperator(key).empty()) {
        if (pendingExponent) {
            if (key == "+" || key == "−" || key == "-") {
                if (!exponentSign)
                    m_expression.pop_back();
                m_expression += key == "+" ? "+" : "-";
            }
            return;
        }
        const bool unary = m_scientificKeys && (key == "−" || key == "+")
            && (text.empty() || text.ends_with("(") || !ending(text, {"^", "×", "÷", "*", "/"}).empty());
        if (unary) {
            m_expression += key;
            return;
        }
        if (m_expression.empty())
            m_expression = "0";
        else if (text.ends_with("("))
            return;
        else if (!op.empty()) {
            const size_t before = text.size() - op.size();
            const std::string_view previous = trailingOperator(text.substr(0, before));
            if (m_scientificKeys && (op == "−" || op == "+" || op == "-")) {
                if (before == 0 || text.substr(0, before).ends_with("("))
                    return;
                if (!previous.empty()) {
                    erase(before - previous.size(), previous.size() + op.size());
                    m_expression += key;
                    return;
                }
            }
            erase(before, op.size());
        }
        else if (text.ends_with("."))
            erase(text.size() - 1, 1);
        m_expression += key;
        return;
    }

    const size_t operand = operandStart(text);
    const bool hasOperand = operand < text.size() && !pendingExponent;
    if (key == "±") {
        if (hasOperand) {
            const std::string_view value = text.substr(operand);
            if (value.starts_with("−"))
                erase(operand, std::string_view("−").size());
            else if (value.starts_with("-"))
                erase(operand, 1);
            else if (value.starts_with("+")) {
                erase(operand, 1);
                insert(operand, "−");
            } else {
                insert(operand, "−");
            }
        } else if (!pendingExponent) {
            if ((op == "−" || op == "-") && isUnaryPosition(text.substr(0, text.size() - op.size())))
                erase(text.size() - op.size(), op.size());
            else
                m_expression += "−";
        }
        return;
    }
    for (const std::string_view function : kFunctions) {
        if (key == function) {
            if (pendingExponent)
                return;
            insert(operand, std::string(function) + "(");
            if (hasOperand)
                m_expression += ")";
            return;
        }
    }
    if (key == "(" || key == "π" || key == "e") {
        if (!pendingExponent) {
            if (hasOperand)
                m_expression += "×";
            m_expression += key;
        }
        return;
    }
    if (key == ")") {
        if (hasOperand && openGroups(text) > 0)
            m_expression += ")";
        return;
    }
    if (key == "%" || key == "!" || key == "²" || key == "³") {
        if (hasOperand && (key != "%" || !text.ends_with("%"))) {
            const std::string_view value = text.substr(operand);
            const bool wrap = key != "%" && (value.starts_with("−") || value.starts_with("-"));
            if (text.ends_with("."))
                erase(text.size() - 1, 1);
            if (wrap) {
                insert(operand, "(");
                m_expression += ")";
            }
            m_expression += key;
        }
        return;
    }
    if (!numberKey || (!hasOperand && !number.empty() && !exponent))
        return;
    if (hasOperand && number.empty()) {
        if (!m_scientificKeys)
            return;
        m_expression += "×";
        m_expression += key == "." ? "0." : key == "00" ? "0" : key;
        return;
    }
    if (m_answerOffset && *m_answerOffset + m_shownResult.size() == text.size()
        && (key != "." || (!exponent && number.find('.') == std::string_view::npos))) {
        m_answerOffset.reset();
    }
    if (exponent) {
        if (key != ".")
            m_expression += key;
        return;
    }
    if (key == ".") {
        if (number.find('.') == std::string_view::npos)
            m_expression += number.empty() ? "0." : ".";
    } else if (key == "00") {
        if (number != "0")
            m_expression += number.empty() ? "0" : "00";
    } else if (number == "0") {
        erase(text.size() - 1, 1);
        m_expression += key;
    } else {
        m_expression += key;
    }
}

Evaluator::Result Calculator::evaluateEntry(Evaluator& evaluator) const
{
    std::string source = completeGroups(m_expression);
    if (m_answerOffset)
        source.replace(*m_answerOffset, m_shownResult.size(), "ans");
    return evaluator.evaluate(source, Evaluator::Syntax::Scientific);
}

Evaluator::Result Calculator::preview() const
{
    if (m_showingResult)
        return {m_evaluator.ans()};
    Evaluator evaluator = m_evaluator;
    return evaluateEntry(evaluator);
}

void Calculator::pasteExpression(std::string text)
{
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return;
    text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    Evaluator evaluator = m_evaluator;
    const Evaluator::Result result = evaluator.evaluate(completeGroups(text), Evaluator::Syntax::Scientific);
    m_lastResult = {};
    if (result.error == Evaluator::Error::Syntax) {
        m_lastResult = result;
        return;
    }
    m_expression = std::move(text);
    m_answerOffset.reset();
    m_showingResult = false;
}

void Calculator::setValue(const Decimal& value)
{
    m_expression = m_scientificKeys ? formatCompact(value) : format(value);
    m_shownResult = m_expression;
    m_answerOffset = 0;
    m_showingResult = true;
    m_evaluator.setAns(value);
    m_lastResult = {value};
}

std::optional<std::string> Calculator::calculate(const std::string& expression)
{
    // Callers can continue a calculation using the last result as shown.
    std::string source = expression;
    if (!m_shownResult.empty() && expression.size() > m_shownResult.size() && expression.starts_with(m_shownResult)) {
        const char next = expression[m_shownResult.size()];
        if (!isDigit(next) && next != '.')
            source = "ans" + expression.substr(m_shownResult.size());
    }

    m_lastResult = m_evaluator.evaluate(source, m_scientificKeys ? Evaluator::Syntax::Scientific : Evaluator::Syntax::Basic);
    if (!m_lastResult.value)
        return std::nullopt;

    const std::string result = m_scientificKeys ? formatCompact(*m_lastResult.value) : format(*m_lastResult.value);
    if (expression != result)
        m_history.push_back(expression + " = " + result);
    m_shownResult = result;
    m_answerOffset.reset();
    return result;
}

void Calculator::clearHistory()
{
    m_history.clear();
}

std::string Calculator::format(const Decimal& value)
{
    return value.toFixed(DisplayDecimals);
}

std::string Calculator::formatCompact(const Decimal& value)
{
    const Decimal rounded = value.rounded(12);
    const int64_t scale = rounded.adjustedExponent();
    if (scale > 11 || scale < -6)
        return rounded.toScientific(12);
    return rounded.toString();
}

std::string Calculator::backspace(const std::string& text)
{
    size_t end = text.size();
    if (end == 0)
        return text;
    --end;
    while (end > 0 && isContinuationByte(text[end]))
        --end;
    return text.substr(0, end);
}
