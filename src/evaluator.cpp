// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "evaluator.h"
#include "mathfunctions.h"

#include <algorithm>
#include <string>
#include <vector>

// The significant digits of anything not a whole number.
static constexpr int kDigits = Decimal::Precision;
// Results below 10^1000.
static constexpr int64_t kLargestExponent = 999;
// Enough for every whole number below the limit, and a digit to round on.
static constexpr int kExactDigits = kLargestExponent + 2;
// Smaller magnitudes are zero.
static constexpr int64_t kSmallestExponent = -1000;
static constexpr int kMathDigits = 60;
static constexpr int kMaxDepth = 128;
static const Decimal kOne(1);

namespace {

enum class TokenKind {
    Number,
    Ans,
    Plus,
    Minus,
    Times,
    Divide,
    Percent,
    Name,
    Open,
    Close,
    Power,
    Factorial,
    Squared,
    Cubed,
    End,
};

struct Token
{
    TokenKind kind;
    size_t position = 0;
    Decimal value;
    std::string_view name{};
};

// An operand and whether it ended in %, for a ± b%.
struct Operand
{
    Decimal value;
    bool percent = false;
    // The value before the last %.
    Decimal percentBase{};
};

} // namespace

struct Symbol
{
    const char* text;
    TokenKind kind;
};

static const Symbol kSymbols[] = {
    {"+", TokenKind::Plus},  {"-", TokenKind::Minus},  {"−", TokenKind::Minus},  {"×", TokenKind::Times},
    {"*", TokenKind::Times}, {"÷", TokenKind::Divide}, {"/", TokenKind::Divide}, {"%", TokenKind::Percent},
};

static const Symbol kScientificSymbols[] = {
    {"(", TokenKind::Open}, {")", TokenKind::Close}, {"^", TokenKind::Power}, {"!", TokenKind::Factorial},
    {"²", TokenKind::Squared}, {"³", TokenKind::Cubed},
};

static bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

static bool isLetter(char c)
{
    return c >= 'a' && c <= 'z';
}

static std::optional<std::vector<Token>> tokenize(std::string_view text, bool scientific, size_t* errorPosition)
{
    std::vector<Token> tokens;
    size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == ' ' || c == '\t' || (scientific && (c == '\n' || c == '\r'))) {
            ++i;
            continue;
        }
        if (isDigit(c) || c == '.') {
            const size_t start = i;
            bool point = false;
            while (i < text.size() && (isDigit(text[i]) || text[i] == '.')) {
                if (text[i] == '.') {
                    if (point)
                        break;
                    point = true;
                }
                ++i;
            }
            if (scientific && i < text.size()
                && (text[i] == 'E' || (text[i] == 'e' && i + 1 < text.size()
                    && (isDigit(text[i + 1]) || text[i + 1] == '-' || text[i + 1] == '+')))) {
                ++i;
                if (i < text.size() && (text[i] == '-' || text[i] == '+'))
                    ++i;
                while (i < text.size() && isDigit(text[i]))
                    ++i;
            }
            const std::optional<Decimal> value = Decimal::parse(text.substr(start, i - start));
            if (!value) {
                *errorPosition = start;
                return std::nullopt;
            }
            tokens.push_back({TokenKind::Number, start, *value});
            continue;
        }
        if (text.substr(i).starts_with("ans")) {
            tokens.push_back({TokenKind::Ans, i, {}});
            i += 3;
            continue;
        }
        if (scientific && (isLetter(c) || text.substr(i).starts_with("π"))) {
            const size_t start = i;
            if (isLetter(c)) {
                while (i < text.size() && (isLetter(text[i]) || isDigit(text[i])))
                    ++i;
            } else {
                i += std::string_view("π").size();
            }
            tokens.push_back({TokenKind::Name, start, {}, text.substr(start, i - start)});
            continue;
        }
        const auto takeSymbol = [&](const auto& symbols) {
            for (const Symbol& symbol : symbols) {
                const std::string_view spelling = symbol.text;
                if (text.substr(i).starts_with(spelling)) {
                    tokens.push_back({symbol.kind, i, {}});
                    i += spelling.size();
                    return true;
                }
            }
            return false;
        };
        if (!takeSymbol(kSymbols) && !(scientific && takeSymbol(kScientificSymbols))) {
            *errorPosition = i;
            return std::nullopt;
        }
    }
    tokens.push_back({TokenKind::End, text.size(), {}});
    return tokens;
}

struct Evaluator::Parser
{
    const Evaluator& evaluator;
    std::vector<Token> tokens;
    bool scientific;
    size_t index = 0;
    Result failure{};
    int depth = 0;

    const Token& peek() const { return tokens[index]; }
    const Token& next() { return tokens[index++]; }

    bool failed() const { return failure.error != Error::None; }

    std::nullopt_t fail(Error error, size_t position = 0)
    {
        if (!failed()) {
            failure.error = error;
            failure.position = position;
        }
        return std::nullopt;
    }

    // Whole numbers keep every digit through +, − and ×; anything else keeps the precision.
    static int digitsFor(const Decimal& a, const Decimal& b)
    {
        return a.isInteger() && b.isInteger() ? kExactDigits : kDigits;
    }

    std::optional<Decimal> checked(const Decimal& value)
    {
        if (value.isZero())
            return value;
        const int64_t exponent = value.adjustedExponent();
        if (exponent > kLargestExponent)
            return fail(Error::Overflow);
        if (exponent < kSmallestExponent)
            return Decimal();
        return value;
    }

    std::optional<Operand> expression()
    {
        std::optional<Operand> left = term();
        if (!left)
            return std::nullopt;
        while (peek().kind == TokenKind::Plus || peek().kind == TokenKind::Minus) {
            const bool plus = next().kind == TokenKind::Plus;
            const std::optional<Operand> right = term();
            if (!right)
                return std::nullopt;
            Decimal amount = right->value;
            if (right->percent)
                amount = Decimal::divide(left->value * right->percentBase, Decimal(100));
            const int digits = digitsFor(left->value, amount);
            const std::optional<Decimal> sum = checked(plus ? Decimal::add(left->value, amount, digits)
                                                            : Decimal::subtract(left->value, amount, digits));
            if (!sum)
                return std::nullopt;
            left = Operand{*sum};
        }
        return left;
    }

    std::optional<Operand> term()
    {
        std::optional<Operand> left = unary();
        if (!left)
            return std::nullopt;
        while (peek().kind == TokenKind::Times || peek().kind == TokenKind::Divide
               || (scientific && (peek().kind == TokenKind::Open || peek().kind == TokenKind::Name
                                  || peek().kind == TokenKind::Ans))) {
            const bool divide = peek().kind == TokenKind::Divide;
            const size_t position = peek().position;
            if (divide || peek().kind == TokenKind::Times)
                next();
            const std::optional<Operand> right = unary();
            if (!right)
                return std::nullopt;
            std::optional<Decimal> result;
            if (!divide) {
                result = checked(Decimal::multiply(left->value, right->value, digitsFor(left->value, right->value)));
            } else {
                if (right->value.isZero())
                    return fail(Error::DivisionByZero, position);
                result = checked(left->value / right->value);
            }
            if (!result)
                return std::nullopt;
            left = Operand{*result};
        }
        return left;
    }

    std::optional<Operand> unary()
    {
        if (depth == kMaxDepth)
            return fail(Error::Syntax, peek().position);
        bool negative = false;
        while (peek().kind == TokenKind::Plus || peek().kind == TokenKind::Minus)
            negative ^= next().kind == TokenKind::Minus;
        ++depth;
        std::optional<Operand> operand = power();
        --depth;
        if (operand && negative) {
            operand->value = -operand->value;
            operand->percentBase = -operand->percentBase;
        }
        return operand;
    }

    std::optional<Operand> power()
    {
        std::optional<Operand> base = postfix();
        if (!base || peek().kind != TokenKind::Power)
            return base;
        const size_t position = next().position;
        const auto exponent = unary();
        if (!exponent)
            return std::nullopt;
        const auto value = raise(base->value, exponent->value, position);
        return value ? std::optional<Operand>(Operand{*value}) : std::nullopt;
    }

    std::optional<Operand> postfix()
    {
        std::optional<Operand> operand = primary();
        if (!operand)
            return std::nullopt;
        while (true) {
            const Token& token = peek();
            std::optional<Decimal> value;
            switch (token.kind) {
            case TokenKind::Percent:
                operand->percentBase = operand->value;
                operand->value = operand->value / Decimal(100);
                operand->percent = true;
                next();
                continue;
            case TokenKind::Squared:
            case TokenKind::Cubed:
                value = raise(operand->value, Decimal(token.kind == TokenKind::Squared ? 2 : 3), token.position);
                break;
            case TokenKind::Factorial:
                value = factorial(operand->value, token.position);
                break;
            default:
                return operand;
            }
            if (!value)
                return std::nullopt;
            operand = Operand{*value};
            next();
        }
    }

    std::optional<Operand> primary()
    {
        const Token& token = next();
        if (token.kind == TokenKind::Number) {
            const std::optional<Decimal> value = checked(token.value);
            if (!value)
                return std::nullopt;
            return Operand{*value};
        }
        if (token.kind == TokenKind::Ans)
            return Operand{evaluator.m_ans};
        if (token.kind == TokenKind::Open)
            return group();
        if (token.kind == TokenKind::Name) {
            if (token.name == "pi" || token.name == "π")
                return Operand{math::pi(kDigits)};
            if (token.name == "e")
                return Operand{math::exp(kOne, kMathDigits)};
            if (peek().kind != TokenKind::Open)
                return fail(Error::Syntax, token.position);
            next();
            const auto argument = group();
            if (!argument)
                return std::nullopt;
            const auto value = call(token.name, argument->value, token.position);
            return value ? std::optional<Operand>(Operand{*value}) : std::nullopt;
        }
        return fail(Error::Syntax, token.position);
    }

    std::optional<Operand> group()
    {
        auto value = expression();
        if (!value)
            return std::nullopt;
        if (peek().kind != TokenKind::Close)
            return fail(Error::Syntax, peek().position);
        next();
        return value;
    }

    std::optional<Decimal> factorial(const Decimal& value, size_t position);
    std::optional<Decimal> raise(const Decimal& base, const Decimal& exponent, size_t position);
    std::optional<Decimal> exponential(const Decimal& exponent, size_t position);
    std::optional<Decimal> call(std::string_view name, const Decimal& x, size_t position);
};

std::optional<Decimal> Evaluator::Parser::factorial(const Decimal& value, size_t position)
{
    if (!value.isInteger() || value.isNegative())
        return fail(Error::Domain, position);
    if (value > Decimal(449))
        return fail(Error::Overflow, position);
    Natural product(1);
    for (uint32_t i = 2; i <= uint32_t(value.toDouble()); ++i)
        product = product * i;
    return Decimal(std::move(product), 0);
}

std::optional<Decimal> Evaluator::Parser::raise(const Decimal& base, const Decimal& exponent, size_t position)
{
    if (exponent.isZero())
        return kOne;
    if (base.isZero()) {
        if (exponent.isNegative())
            return fail(Error::DivisionByZero, position);
        return Decimal();
    }
    if (base.isNegative() && !exponent.isInteger())
        return fail(Error::Domain, position);
    const Decimal magnitude = base.abs();
    const bool negative = base.isNegative() && exponent.exponent() == 0 && exponent.coefficient().isOdd();
    if (magnitude == kOne)
        return negative ? -kOne : kOne;

    if (!exponent.isInteger() || exponent.abs() > Decimal(1000)) {
        const Decimal logResult = exponent * math::ln(magnitude, kMathDigits);
        if (logResult > Decimal(2303))
            return fail(Error::Overflow, position);
        if (logResult < Decimal(-2303))
            return Decimal();
        if (!exponent.isInteger()) {
            if (exponent == *Decimal::parse("0.5"))
                return math::sqrt(base, kMathDigits);
            return exponential(logResult, position);
        }
        if (logResult.adjustedExponent() < -kMathDigits)
            return negative ? -kOne : kOne;
    }

    const Natural count = exponent.coefficient().shifted(unsigned(exponent.exponent()));
    const int digits = base.isInteger() && !exponent.isNegative() ? kExactDigits : kDigits;
    const Decimal powered = math::power(base, count, digits);
    return checked(exponent.isNegative() ? kOne / powered : powered);
}

std::optional<Decimal> Evaluator::Parser::exponential(const Decimal& exponent, size_t position)
{
    if (exponent > Decimal(2303))
        return fail(Error::Overflow, position);
    if (exponent < Decimal(-2303))
        return Decimal();
    return checked(math::exp(exponent, kMathDigits));
}

std::optional<Decimal> Evaluator::Parser::call(std::string_view name, const Decimal& x, size_t position)
{
    const bool degrees = evaluator.m_angleUnit == AngleUnit::Degrees;
    if (name == "abs")
        return x.abs();
    if (name == "inv") {
        if (x.isZero())
            return fail(Error::DivisionByZero, position);
        return checked(kOne / x);
    }
    if (name == "sqrt") {
        if (x.isNegative())
            return fail(Error::Domain, position);
        return math::sqrt(x, kMathDigits);
    }
    if (name == "cbrt")
        return math::cbrt(x, kMathDigits);
    if (name == "exp")
        return exponential(x, position);
    if (name == "pow10")
        return raise(Decimal(10), x, position);
    if (name == "ln" || name == "log" || name == "log2") {
        if (x <= Decimal())
            return fail(Error::Domain, position);
        if (name == "log" && x.coefficient() == Natural(1))
            return Decimal(x.exponent());
        const Decimal log = math::ln(x, kMathDigits);
        if (name == "ln")
            return log;
        return log / math::ln(Decimal(name == "log2" ? 2 : 10), kMathDigits);
    }
    if (name == "sin" || name == "cos" || name == "tan") {
        std::pair<Decimal, Decimal> values;
        if (degrees) {
            values = math::sinCosDegrees(x, kMathDigits);
        } else {
            const Decimal halfPi = math::pi(kDigits) / Decimal(2);
            const Decimal quarterTurns = *Decimal::parse((x / halfPi).toFixed(0));
            if (x.abs() < Decimal(1000000) && quarterTurns * halfPi == x)
                values = math::sinCosDegrees(quarterTurns * Decimal(90), kMathDigits);
            else
                values = math::sinCosRadians(x, kMathDigits);
        }
        const auto& [sine, cosine] = values;
        if (name == "sin")
            return sine;
        if (name == "cos")
            return cosine;
        if (cosine.isZero())
            return fail(Error::Domain, position);
        return checked(sine / cosine);
    }
    if (name == "asin" || name == "acos" || name == "atan") {
        const Decimal halfPi = math::pi(kMathDigits + 10) / Decimal(2);
        const Decimal magnitude = x.abs();
        Decimal angle;
        if (name == "atan") {
            angle = math::atan(x, kMathDigits);
        } else {
            if (magnitude > kOne)
                return fail(Error::Domain, position);
            const Decimal root = math::sqrt((kOne - magnitude) * (kOne + magnitude), kMathDigits + 10);
            if (name == "asin") {
                angle = root.isZero() ? halfPi : math::atan(magnitude / root, kMathDigits);
                if (x.isNegative())
                    angle = -angle;
            } else {
                angle = x.isZero() ? halfPi : math::atan(root / magnitude, kMathDigits);
                if (x.isNegative())
                    angle = halfPi * Decimal(2) - angle;
            }
        }
        return degrees ? angle * Decimal(90) / halfPi : angle;
    }
    return fail(Error::Syntax, position);
}

Evaluator::Result Evaluator::evaluate(std::string_view expression, Syntax syntax)
{
    Result result;
    size_t errorPosition = 0;
    std::optional<std::vector<Token>> tokens = tokenize(expression, syntax == Syntax::Scientific, &errorPosition);
    if (!tokens) {
        result.error = Error::Syntax;
        result.position = errorPosition;
        return result;
    }
    if (tokens->size() == 1) {
        result.error = Error::Empty;
        return result;
    }

    Parser parser{*this, std::move(*tokens), syntax == Syntax::Scientific};
    const std::optional<Operand> value = parser.expression();
    if (value && parser.peek().kind != TokenKind::End)
        parser.fail(Error::Syntax, parser.peek().position);
    if (parser.failed())
        return parser.failure;

    result.value = parser.checked(value->value);
    if (parser.failed())
        return parser.failure;
    m_ans = *result.value;
    return result;
}
