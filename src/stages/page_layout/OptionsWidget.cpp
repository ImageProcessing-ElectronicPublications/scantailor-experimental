/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
    Copyright (C) 2015  Joseph Artsimovich <joseph.artsimovich@gmail.com>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <assert.h>
#include <boost/foreach.hpp>
#include <QApplication>
#include <QStyle>
#include <QIcon>
#include <QPixmap>
#include <QString>
#include <QSettings>
#include <QVariant>
#include "OptionsWidget.h"
#include "Settings.h"
#include "ApplyDialog.h"
#include "../../Utils.h"
#include "ScopedIncDec.h"
#include "PageInfo.h"
#include "PageId.h"
#include "imageproc/Constants.h"

using namespace imageproc::constants;

namespace page_layout
{

OptionsWidget::OptionsWidget(
    IntrusivePtr<Settings> const& settings,
    PageSelectionAccessor const& page_selection_accessor)
    : m_ptrSettings(settings)
    , m_pageSelectionAccessor(page_selection_accessor)
    , m_ignoreMarginChanges(0)
    , m_ignoreMatchSizeModeChanges(0)
    , m_leftRightLinked(true)
    , m_topBottomLinked(true)
{
    {
        QSettings app_settings;
        m_leftRightLinked = app_settings.value("margins/leftRightLinked", true).toBool();
        m_topBottomLinked = app_settings.value("margins/topBottomLinked", true).toBool();
    }

    m_hchainIcon.addPixmap(
        QPixmap(QString::fromUtf8(":/icons/stock-hchain-24.png"))
    );
    m_hchainBrokenIcon.addPixmap(
        QPixmap(QString::fromUtf8(":/icons/stock-hchain-broken-24.png"))
    );

    m_vchainIcon.addPixmap(
        QPixmap(QString::fromUtf8(":/icons/stock-vchain-24.png"))
    );
    m_vchainBrokenIcon.addPixmap(
        QPixmap(QString::fromUtf8(":/icons/stock-vchain-broken-24.png"))
    );

    setupUi(this);

    QIcon warningIcon(QApplication::style()->standardIcon(QStyle::SP_MessageBoxWarning));
    warningIconLabel->setPixmap(warningIcon.pixmap(48, 48));

    updateLinkDisplayH(leftRightLink, m_leftRightLinked);
    updateLinkDisplayV(topBottomLink, m_topBottomLinked);
    enableDisableAlignmentButtons();

    Utils::mapSetValue(
        m_alignmentByButton, alignTopLeftBtn,
        Alignment(Alignment::TOP, Alignment::LEFT)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignTopBtn,
        Alignment(Alignment::TOP, Alignment::HCENTER)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignTopRightBtn,
        Alignment(Alignment::TOP, Alignment::RIGHT)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignLeftBtn,
        Alignment(Alignment::VCENTER, Alignment::LEFT)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignCenterBtn,
        Alignment(Alignment::VCENTER, Alignment::HCENTER)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignRightBtn,
        Alignment(Alignment::VCENTER, Alignment::RIGHT)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignBottomLeftBtn,
        Alignment(Alignment::BOTTOM, Alignment::LEFT)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignBottomBtn,
        Alignment(Alignment::BOTTOM, Alignment::HCENTER)
    );
    Utils::mapSetValue(
        m_alignmentByButton, alignBottomRightBtn,
        Alignment(Alignment::BOTTOM, Alignment::RIGHT)
    );

    connect(
        framingsGroupEmpty, SIGNAL(clicked(bool)),
        this, SLOT(framingsGroupToggled(bool))
    );
    connect(
        framingsGroup, SIGNAL(clicked(bool)),
        this, SLOT(framingsGroupToggled(bool))
    );
    connect(
        extraWMarginSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(extraWMarginChanged(double))
    );
    connect(
        extraHMarginSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(extraHMarginChanged(double))
    );
    connect(
        applyFramingsBtn, SIGNAL(applyRequested(bool)),
        this, SLOT(showApplyFramingsDialog(bool))
    );
    connect(
        marginsGroupEmpty, SIGNAL(clicked(bool)),
        this, SLOT(marginsGroupToggled(bool))
    );
    connect(
        marginsGroup, SIGNAL(clicked(bool)),
        this, SLOT(marginsGroupToggled(bool))
    );
    connect(
        topMarginSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(vertMarginsChanged(double))
    );
    connect(
        bottomMarginSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(vertMarginsChanged(double))
    );
    connect(
        leftMarginSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(horMarginsChanged(double))
    );
    connect(
        rightMarginSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(horMarginsChanged(double))
    );
    connect(
        topBottomLink, SIGNAL(clicked()),
        this, SLOT(topBottomLinkClicked())
    );
    connect(
        leftRightLink, SIGNAL(clicked()),
        this, SLOT(leftRightLinkClicked())
    );
    connect(
        applyMarginsBtn, SIGNAL(applyRequested(bool)),
        this, SLOT(showApplyMarginsDialog(bool))
    );
    connect(
        alignmentGroupEmpty, SIGNAL(clicked(bool)),
        this, SLOT(alignmentGroupToggled(bool))
    );
    connect(
        alignmentGroup, SIGNAL(clicked(bool)),
        this, SLOT(alignmentGroupToggled(bool))
    );
    connect(
        matchSizeDisabledRb, SIGNAL(toggled(bool)),
        this, SLOT(matchSizeDisabledToggled(bool))
    );
    connect(
        matchSizeMarginsRb, SIGNAL(toggled(bool)),
        this, SLOT(matchSizeMarginsToggled(bool))
    );
    connect(
        matchSizeScaleRb, SIGNAL(toggled(bool)),
        this, SLOT(matchSizeScaleToggled(bool))
    );
    connect(
        matchSizeAffineRb, SIGNAL(toggled(bool)),
        this, SLOT(matchSizeAffineToggled(bool))
    );
    connect(
        applyAlignmentBtn, SIGNAL(applyRequested(bool)),
        this, SLOT(showApplyAlignmentDialog(bool))
    );
    connect(
        subScaleGroupEmpty, SIGNAL(clicked(bool)),
        this, SLOT(subScaleGroupToggled(bool))
    );
    connect(
        subScaleGroup, SIGNAL(clicked(bool)),
        this, SLOT(subScaleGroupToggled(bool))
    );
    connect(
        subScaleFactorWidth, SIGNAL(valueChanged(double)),
        this, SLOT(subScaleWidthChanged(double))
    );
    connect(
        subScaleFactorHeight, SIGNAL(valueChanged(double)),
        this, SLOT(subScaleHeightChanged(double))
    );
    connect(
        applySubScaleBtn, SIGNAL(applyRequested(bool)),
        this, SLOT(showApplySubScaleDialog(bool))
    );

    typedef AlignmentByButton::value_type KeyVal;
    BOOST_FOREACH (KeyVal const& kv, m_alignmentByButton)
    {
        connect(
            kv.first, SIGNAL(clicked()),
            this, SLOT(alignmentButtonClicked())
        );
    }
}

OptionsWidget::~OptionsWidget()
{
}

bool OptionsWidget::disconnectAll(void)
{
    bool result = true;

    if(!FilterOptionsWidget::disconnectAll()) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::leftRightLinkToggled(bool)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::topBottomLinkToggled(bool)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::matchSizeModeChanged(MatchSizeMode const&)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::subScaleWidthChanged(double)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::subScaleHeightChanged(double)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::alignmentChanged(Alignment const&)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::framingsChanged(Framings const&)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::subScaleChanged(Framings const&)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::marginsSetLocally(RelativeMargins const&)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::aggregateHardSizeChanged()), 0, 0)) result = false;

    return result;
}

void
OptionsWidget::preUpdateUI(
    PageId const& page_id,
    RelativeMargins const& margins,
    MatchSizeMode const& match_size_mode,
    Alignment const& alignment,
    Framings const& framings,
    SubScale const& sub_scale)
{
    m_pageId = page_id;
    m_margins = margins;
    m_matchSizeMode = match_size_mode;
    m_alignment = alignment;
    m_framings = framings;
    m_subscale = sub_scale;

    for (auto const& kv : m_alignmentByButton)
    {
        if (kv.second == m_alignment)
        {
            kv.first->setChecked(true);
        }
    }

    {
        ScopedIncDec<int> const guard(m_ignoreMatchSizeModeChanges);

        switch (match_size_mode.get())
        {
        case MatchSizeMode::M_DISABLED:
            matchSizeDisabledRb->setChecked(true);
            break;
        case MatchSizeMode::M_GROW_MARGINS:
            matchSizeMarginsRb->setChecked(true);
            break;
        case MatchSizeMode::M_SCALE:
            matchSizeScaleRb->setChecked(true);
            break;
        case MatchSizeMode::M_AFFINE:
            matchSizeAffineRb->setChecked(true);
            break;
        }
        subScaleFactorWidth->setValue(sub_scale.getWidth());
        subScaleFactorHeight->setValue(sub_scale.getHeight());
    }


    enableDisableAlignmentButtons();

    m_leftRightLinked = m_leftRightLinked && margins.horizontalMarginsApproxEqual();
    m_topBottomLinked = m_topBottomLinked && margins.verticalMarginsApproxEqual();

    updateFramingsDisplay();
    updateMarginsDisplay();
    updateLinkDisplayH(leftRightLink, m_leftRightLinked);
    updateLinkDisplayV(topBottomLink, m_topBottomLinked);
    updateSubScaleDisplay();
    updateSizeDisplay();

    marginsGroup->setVisible(marginsGroup->isChecked());
    marginsGroupEmpty->setVisible(!marginsGroup->isChecked());
    alignmentGroup->setVisible(alignmentGroup->isChecked());
    alignmentGroupEmpty->setVisible(!alignmentGroup->isChecked());
    marginsGroup->setEnabled(false);
    alignmentGroup->setEnabled(false);
    subScaleGroup->setEnabled(false);
    missingContentBoxGroup->setVisible(false);
}

void
OptionsWidget::postUpdateUI(bool have_content_box)
{
    if (have_content_box)
    {
        marginsGroup->setVisible(marginsGroup->isChecked());
        marginsGroupEmpty->setVisible(!marginsGroup->isChecked());
        alignmentGroup->setVisible(alignmentGroup->isChecked());
        alignmentGroupEmpty->setVisible(!alignmentGroup->isChecked());
        subScaleGroup->setVisible(subScaleGroup->isChecked());
        subScaleGroupEmpty->setVisible(!subScaleGroup->isChecked());

        marginsGroup->setEnabled(true);
        alignmentGroup->setEnabled(true);
        subScaleGroup->setEnabled(true);
    }
    else
    {
        marginsGroup->setVisible(have_content_box);
        marginsGroupEmpty->setVisible(have_content_box);
        alignmentGroup->setVisible(have_content_box);
        alignmentGroupEmpty->setVisible(have_content_box);
        subScaleGroup->setVisible(have_content_box);
        subScaleGroupEmpty->setVisible(have_content_box);
    }

    updateSizeDisplay();

    missingContentBoxGroup->setVisible(!have_content_box);
}

void
OptionsWidget::marginsSetExternally(RelativeMargins const& margins)
{
    m_margins = margins;

    updateMarginsDisplay();
    updateSizeDisplay();
}

void
OptionsWidget::framingsGroupToggled(bool const checked)
{
    framingsGroupEmpty->setVisible(!checked);
    framingsGroupEmpty->setChecked(checked);
    framingsGroup->setVisible(checked);
    framingsGroup->setChecked(checked);
}

void
OptionsWidget::extraWMarginChanged(double const val)
{
    if (m_ignoreMarginChanges)
    {
        return;
    }

    extraWMarginSpinBox->setValue(val);

    m_framings.setFramingWidth(extraWMarginSpinBox->value() * 0.01);

    updateFramingsDisplay();
    emit framingsChanged(m_framings);
    emit marginsSetLocally(m_margins);
    updateSizeDisplay();
}

void
OptionsWidget::extraHMarginChanged(double const val)
{
    if (m_ignoreMarginChanges)
    {
        return;
    }

    extraHMarginSpinBox->setValue(val);

    m_framings.setFramingHeight(extraHMarginSpinBox->value() * 0.01);

    updateFramingsDisplay();
    emit framingsChanged(m_framings);
    emit marginsSetLocally(m_margins);
    updateSizeDisplay();
}

void
OptionsWidget::marginsGroupToggled(bool const checked)
{
    marginsGroupEmpty->setVisible(!checked);
    marginsGroupEmpty->setChecked(checked);
    marginsGroup->setVisible(checked);
    marginsGroup->setChecked(checked);
}

void
OptionsWidget::horMarginsChanged(double const val)
{
    if (m_ignoreMarginChanges)
    {
        return;
    }

    if (m_leftRightLinked)
    {
        ScopedIncDec<int> const ingore_scope(m_ignoreMarginChanges);
        leftMarginSpinBox->setValue(val);
        rightMarginSpinBox->setValue(val);
    }

    m_margins.setLeft(leftMarginSpinBox->value() * 0.01);
    m_margins.setRight(rightMarginSpinBox->value() * 0.01);

    emit marginsSetLocally(m_margins);
    updateSizeDisplay();
}

void
OptionsWidget::vertMarginsChanged(double const val)
{
    if (m_ignoreMarginChanges)
    {
        return;
    }

    if (m_topBottomLinked)
    {
        ScopedIncDec<int> const ingore_scope(m_ignoreMarginChanges);
        topMarginSpinBox->setValue(val);
        bottomMarginSpinBox->setValue(val);
    }

    m_margins.setTop(topMarginSpinBox->value() * 0.01);
    m_margins.setBottom(bottomMarginSpinBox->value() * 0.01);

    emit marginsSetLocally(m_margins);
    updateSizeDisplay();
}

void
OptionsWidget::topBottomLinkClicked()
{
    m_topBottomLinked = !m_topBottomLinked;
    QSettings().setValue("margins/topBottomLinked", m_topBottomLinked);
    updateLinkDisplayV(topBottomLink, m_topBottomLinked);
    topBottomLinkToggled(m_topBottomLinked);
}

void
OptionsWidget::leftRightLinkClicked()
{
    m_leftRightLinked = !m_leftRightLinked;
    QSettings().setValue("margins/leftRightLinked", m_leftRightLinked);
    updateLinkDisplayH(leftRightLink, m_leftRightLinked);
    leftRightLinkToggled(m_leftRightLinked);
}

void
OptionsWidget::alignmentGroupToggled(bool const checked)
{
    alignmentGroupEmpty->setVisible(!checked);
    alignmentGroupEmpty->setChecked(checked);
    alignmentGroup->setVisible(checked);
    alignmentGroup->setChecked(checked);
}

void
OptionsWidget::matchSizeDisabledToggled(bool selected)
{
    if (!selected || m_ignoreMatchSizeModeChanges)
    {
        return;
    }

    m_matchSizeMode.set(MatchSizeMode::M_DISABLED);

    enableDisableAlignmentButtons();
    emit matchSizeModeChanged(m_matchSizeMode);
    updateSizeDisplay();
}

void
OptionsWidget::matchSizeMarginsToggled(bool selected)
{
    if (!selected || m_ignoreMatchSizeModeChanges)
    {
        return;
    }

    m_matchSizeMode.set(MatchSizeMode::M_GROW_MARGINS);

    enableDisableAlignmentButtons();
    emit matchSizeModeChanged(m_matchSizeMode);
    updateSizeDisplay();
}

void
OptionsWidget::matchSizeScaleToggled(bool selected)
{
    if (!selected || m_ignoreMatchSizeModeChanges)
    {
        return;
    }

    m_matchSizeMode.set(MatchSizeMode::M_SCALE);

    enableDisableAlignmentButtons();
    emit matchSizeModeChanged(m_matchSizeMode);
    updateSizeDisplay();
}

void
OptionsWidget::matchSizeAffineToggled(bool selected)
{
    if (!selected || m_ignoreMatchSizeModeChanges)
    {
        return;
    }

    m_matchSizeMode.set(MatchSizeMode::M_AFFINE);

    enableDisableAlignmentButtons();
    emit matchSizeModeChanged(m_matchSizeMode);
    updateSizeDisplay();
}

void
OptionsWidget::subScaleGroupToggled(bool const checked)
{
    subScaleGroupEmpty->setVisible(!checked);
    subScaleGroupEmpty->setChecked(checked);
    subScaleGroup->setVisible(checked);
    subScaleGroup->setChecked(checked);
}

void
OptionsWidget::subScaleWidthChanged(double const value)
{
    if (m_ignoreMatchSizeModeChanges)
    {
        return;
    }

    m_subscale.setWidth(value);

    enableDisableAlignmentButtons();
    emit subScaleChanged(m_subscale);
    updateSizeDisplay();
}

void
OptionsWidget::subScaleHeightChanged(double const value)
{
    if (m_ignoreMatchSizeModeChanges)
    {
        return;
    }

    m_subscale.setHeight(value);

    enableDisableAlignmentButtons();
    emit subScaleChanged(m_subscale);
    updateSizeDisplay();
}

void
OptionsWidget::alignmentButtonClicked()
{
    QToolButton* const button = dynamic_cast<QToolButton*>(sender());
    assert(button);

    AlignmentByButton::iterator const it(m_alignmentByButton.find(button));
    assert(it != m_alignmentByButton.end());

    m_alignment = it->second;
    emit alignmentChanged(m_alignment);
}

void
OptionsWidget::showApplyFramingsDialog(bool const to_selected_pages)
{
    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Apply Framings"));
    connect(
        dialog, SIGNAL(accepted(std::set<PageId> const&)),
        this, SLOT(applyFramings(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::showApplyMarginsDialog(bool const to_selected_pages)
{
    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Apply Margins"));
    connect(
        dialog, SIGNAL(accepted(std::set<PageId> const&)),
        this, SLOT(applyMargins(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::showApplyAlignmentDialog(bool const to_selected_pages)
{
    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Apply Alignment"));
    connect(
        dialog, SIGNAL(accepted(std::set<PageId> const&)),
        this, SLOT(applyAlignment(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::showApplySubScaleDialog(bool const to_selected_pages)
{
    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Apply Sub Scale"));
    connect(
        dialog, SIGNAL(accepted(std::set<PageId> const&)),
        this, SLOT(applySubScale(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::applyFramings(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    for (PageId const& page_id : pages)
    {
        m_ptrSettings->setPageFramings(page_id, m_framings);
    }

    emit invalidateAllThumbnails();
}

void
OptionsWidget::applyMargins(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    BOOST_FOREACH(PageId const& page_id, pages)
    {
        m_ptrSettings->setHardMargins(page_id, m_margins);
    }

    emit aggregateHardSizeChanged();
    emit invalidateAllThumbnails();
}

void
OptionsWidget::applyAlignment(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    for (PageId const& page_id : pages)
    {
        m_ptrSettings->setPageAlignment(page_id, m_alignment);
        m_ptrSettings->setMatchSizeMode(page_id, m_matchSizeMode);
    }

    emit invalidateAllThumbnails();
}

void
OptionsWidget::applySubScale(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    for (PageId const& page_id : pages)
    {
        m_ptrSettings->setPageSubScale(page_id, m_subscale);
    }

    emit invalidateAllThumbnails();
}

void
OptionsWidget::updateMarginsDisplay()
{
    ScopedIncDec<int> const ignore_scope(m_ignoreMarginChanges);

    topMarginSpinBox->setValue(m_margins.top() * 100.0);
    bottomMarginSpinBox->setValue(m_margins.bottom() * 100.0);
    leftMarginSpinBox->setValue(m_margins.left() * 100.0);
    rightMarginSpinBox->setValue(m_margins.right() * 100.0);
}

void
OptionsWidget::updateLinkDisplayH(QToolButton* button, bool const linked)
{
    button->setIcon(linked ? m_hchainIcon : m_hchainBrokenIcon);
}
void
OptionsWidget::updateLinkDisplayV(QToolButton* button, bool const linked)
{
    button->setIcon(linked ? m_vchainIcon : m_vchainBrokenIcon);
}

void
OptionsWidget::updateFramingsDisplay()
{
    extraWMarginSpinBox->setValue(m_framings.getFramingWidth() * 100.0);
    extraHMarginSpinBox->setValue(m_framings.getFramingHeight() * 100.0);
}

void
OptionsWidget::updateSubScaleDisplay()
{
    subScaleFactorWidth->setValue(m_subscale.getWidth());
    subScaleFactorHeight->setValue(m_subscale.getHeight());
}

void
OptionsWidget::updateSizeDisplay()
{
    QSizeF const agg_size = m_ptrSettings->getAggregateHardSize();
    float const exwidth = m_framings.getFramingWidth();
    float const exheight = m_framings.getFramingHeight();
    float agwidth = agg_size.width();
    float agheight = agg_size.height();

    if(m_matchSizeMode.get() == MatchSizeMode::M_DISABLED)
    {
        QSizeF const content_size = m_ptrSettings->getContentSize(m_pageId);
        RelativeMargins const hard_magrins = m_ptrSettings->getHardMargins(m_pageId);
        double const sub_scale_w = m_subscale.getWidth();
        double const sub_scale_h = m_subscale.getHeight();
        double const pageX = sub_scale_w * content_size.width();
        double const pageY = sub_scale_h * content_size.height();
        double const pagewidthx = pageX;
        double const pagewidthy = pageY * 0.7071067811865475244;
        double const pagewidth = (pagewidthx < pagewidthy) ? pagewidthy : pagewidthx;
        agwidth = pageX + pagewidth * (hard_magrins.left() + hard_magrins.right());
        agheight = pageY + pagewidth * (hard_magrins.top() + hard_magrins.bottom());
    }

    int const outwidth = (int) (agwidth * (1.0f + exwidth) + 0.5f);
    int const outheight = (int) (agheight * (1.0f + exheight) + 0.5f);
    labelExtraWout->setText(tr(" = %1").arg(outwidth));
    labelExtraHout->setText(tr(" = %1").arg(outheight));
}

void
OptionsWidget::enableDisableAlignmentButtons()
{
    bool const enabled = !matchSizeDisabledRb->isChecked();

    alignTopLeftBtn->setEnabled(enabled);
    alignTopBtn->setEnabled(enabled);
    alignTopRightBtn->setEnabled(enabled);
    alignLeftBtn->setEnabled(enabled);
    alignCenterBtn->setEnabled(enabled);
    alignRightBtn->setEnabled(enabled);
    alignBottomLeftBtn->setEnabled(enabled);
    alignBottomBtn->setEnabled(enabled);
    alignBottomRightBtn->setEnabled(enabled);
}

} // namespace page_layout

