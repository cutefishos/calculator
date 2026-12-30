// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "converter.h"
#include "ui/view.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

class ExpressionField;

namespace cutefish::ui {
class Button;
class ComboBox;
class Label;
class RowComboBox;
}

// Shows the source expression and the live result with their unit pickers.
class ConversionView : public cutefish::ui::View
{
public:
    static constexpr double Height = 207;

    ConversionView();

    const units::Unit& from() const;
    const units::Unit& to() const;
    ExpressionField* input() const { return m_input; }
    void swapUnits();
    void setResult(const std::string& text);
    void setError(const std::string& text);
    void retranslate();

    std::function<void()> onUnitsChanged;
    std::function<void()> onSwap;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    void updateUnits();
    cutefish::ui::RectF panelFrame(bool target) const;

    cutefish::ui::ComboBox* m_category;
    cutefish::ui::Button* m_swap;
    cutefish::ui::Label* m_fromLabel;
    cutefish::ui::RowComboBox* m_from;
    ExpressionField* m_input;
    cutefish::ui::Label* m_toLabel;
    cutefish::ui::RowComboBox* m_to;
    cutefish::ui::Label* m_result;
    cutefish::ui::Label* m_error;
    std::vector<std::pair<int, int>> m_selections;
};
