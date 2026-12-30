// SPDX-License-Identifier: BSD-3-Clause

#include "conversionview.h"

#include "colors.h"
#include "expressionfield.h"

#include "base/i18n.h"
#include "ui/button.h"
#include "ui/combo_box.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/row_combo_box.h"
#include "ui/theme.h"

#include <algorithm>

using namespace cutefish::ui;
using cutefish::i18n::format;
using cutefish::i18n::tr;

static constexpr double kControlHeight = 30;
static constexpr double kPanelTop = 43;
static constexpr double kPanelHeight = 76;
static constexpr double kPanelGap = 9;
static constexpr double kValueFontSize = 27;

ConversionView::ConversionView()
    : m_category(addChild<ComboBox>())
    , m_swap(addChild<Button>())
    , m_fromLabel(addChild<Label>())
    , m_from(addChild<RowComboBox>())
    , m_input(addChild<ExpressionField>())
    , m_toLabel(addChild<Label>())
    , m_to(addChild<RowComboBox>())
    , m_result(addChild<Label>())
    , m_error(addChild<Label>())
    , m_selections(units::categories().size(), {0, 1})
{
    setName("conversion");
    m_category->setName("conversion:category");
    m_from->setName("conversion:from");
    m_to->setName("conversion:to");
    m_swap->setName("conversion:swap");
    m_fromLabel->setVerticallyCentered(true);
    m_toLabel->setVerticallyCentered(true);
    m_input->setName("conversion:inputRow");
    m_input->label()->setName("conversion:input");
    m_input->label()->setFontSize(kValueFontSize);
    m_input->label()->setFontFeatures({{"tnum", 1}});
    m_result->setName("conversion:result");
    m_result->setFontSize(kValueFontSize);
    m_result->setFontFeatures({{"tnum", 1}});
    m_result->setWeight(600);
    m_result->setTextAlignment(Label::TextAlignment::Right);
    m_result->setVerticallyCentered(true);
    m_result->setElide(Label::Elide::Middle);
    m_error->setName("conversion:status");
    m_error->setVerticallyCentered(true);
    m_error->setVisible(false);

    m_category->onActivated = [this](int) {
        updateUnits();
        if (onUnitsChanged)
            onUnitsChanged();
    };
    m_from->onActivated = [this](int index) {
        m_selections[m_category->currentIndex()].first = index;
        m_from->setToolTip(m_from->currentText());
        if (onUnitsChanged)
            onUnitsChanged();
    };
    m_to->onActivated = [this](int index) {
        m_selections[m_category->currentIndex()].second = index;
        m_to->setToolTip(m_to->currentText());
        if (onUnitsChanged)
            onUnitsChanged();
    };
    m_swap->onClicked = [this] {
        if (onSwap)
            onSwap();
    };

    retranslate();
}

const units::Unit& ConversionView::from() const
{
    return units::categories()[m_category->currentIndex()].choices[m_from->currentIndex()];
}

const units::Unit& ConversionView::to() const
{
    return units::categories()[m_category->currentIndex()].choices[m_to->currentIndex()];
}

void ConversionView::swapUnits()
{
    auto& [from, to] = m_selections[m_category->currentIndex()];
    std::swap(from, to);
    m_from->setCurrentIndex(from);
    m_to->setCurrentIndex(to);
    m_from->setToolTip(m_from->currentText());
    m_to->setToolTip(m_to->currentText());
}

void ConversionView::setResult(const std::string& text)
{
    m_result->setText(text.empty() ? "—" : text);
    m_result->setToolTip(text);
    m_swap->setEnabled(!text.empty());
}

void ConversionView::setError(const std::string& text)
{
    m_error->setText(text);
    m_error->setToolTip(text);
    m_error->setVisible(!text.empty());
    requestLayout();
}

void ConversionView::updateUnits()
{
    const int category = m_category->currentIndex();
    std::vector<std::string> names;
    for (const units::Unit& unit : units::categories()[category].choices) {
        // TRANSLATORS: Keep the unit symbol first so it fits in the unit picker.
        names.push_back(format(tr("{symbol} — {unit}"), {{"unit", tr(unit.name)}, {"symbol", unit.symbol}}));
    }
    m_from->setItems(names);
    m_to->setItems(std::move(names));
    const auto [from, to] = m_selections[category];
    m_from->setCurrentIndex(from);
    m_to->setCurrentIndex(to);
    m_from->setToolTip(m_from->currentText());
    m_to->setToolTip(m_to->currentText());
}

void ConversionView::retranslate()
{
    m_category->setToolTip(tr("Unit Category"));
    m_fromLabel->setText(tr("From"));
    m_toLabel->setText(tr("To"));
    m_swap->setText(tr("Swap"));
    m_swap->setToolTip(tr("Swap Units"));

    const int index = m_category->currentIndex();
    std::vector<std::string> categories;
    for (const units::Category& category : units::categories())
        categories.emplace_back(tr(category.name));
    m_category->setItems(std::move(categories));
    m_category->setCurrentIndex(index < 0 ? 0 : index);
    updateUnits();
}

RectF ConversionView::panelFrame(bool target) const
{
    const double margin = Theme::current().largeSpacing;
    return {margin, kPanelTop + (target ? kPanelHeight + kPanelGap : 0),
            std::max(0.0, geometry().width - 2 * margin), kPanelHeight};
}

void ConversionView::layout()
{
    const RectF source = panelFrame(false);
    const RectF target = panelFrame(true);
    const double gap = Theme::current().mediumSpacing;
    const double inset = Theme::current().largeSpacing;
    const double swapWidth = std::min(source.width / 2, std::max(68.0, m_swap->sizeHint().width));
    m_category->setGeometry({source.x, 4, std::max(0.0, source.width - swapWidth - gap), kControlHeight});
    m_swap->setGeometry({source.right() - swapWidth, 4, swapWidth, kControlHeight});

    const auto placeUnit = [inset, gap](const RectF& panel, Label* caption, RowComboBox* unit) {
        const double captionWidth = std::min(panel.width / 3, caption->sizeHint().width);
        caption->setGeometry({panel.x + inset, panel.y + 4, captionWidth, kControlHeight});
        const double left = caption->geometry().right() + gap;
        const double right = panel.right() - inset + unit->trailingOverhang();
        const double width = std::max(0.0, std::min(right - left, unit->sizeHint().width));
        unit->setGeometry({right - width, panel.y + 4, width, kControlHeight});
    };
    placeUnit(source, m_fromLabel, m_from);
    placeUnit(target, m_toLabel, m_to);

    m_input->setGeometry({source.x, source.y + 34, source.width, 37});
    const double valueWidth = std::max(0.0, target.width - 2 * inset);
    const double errorWidth = m_error->isVisible() ? std::min(m_error->sizeHint().width + gap, valueWidth * 0.72) : 0;
    m_error->setGeometry({target.x + inset, target.y + 34, errorWidth, 37});
    m_result->setGeometry({target.x + inset + errorWidth, target.y + 34, valueWidth - errorWidth, 37});
}

void ConversionView::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    const auto corners = themeCorners();
    painter.fillRoundedRect(panelFrame(false), theme.bigRadius, color(CalculatorColor::ConversionPanel), corners);
    painter.fillRoundedRect(panelFrame(true), theme.bigRadius, color(CalculatorColor::ConversionPanel), corners);
    painter.fillRoundedRect(panelFrame(true), theme.bigRadius,
                            color(ColorId::Highlight).withAlpha(theme.darkMode ? 0.15 : 0.08), corners);
}
