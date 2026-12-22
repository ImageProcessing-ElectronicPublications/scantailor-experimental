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

#include "OptionsWidget.h"
#include "ApplyDialog.h"
#include "Settings.h"
#include "DistortionType.h"
#include "ScopedIncDec.h"
#include <QSize>
#include <QString>
#include <QColor>
#include <QPalette>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <Qt>
#include <QtGlobal>
#include <math.h>
#include <boost/foreach.hpp>

namespace deskew
{

double const OptionsWidget::MAX_ANGLE = 45.0;

OptionsWidget::OptionsWidget(
    IntrusivePtr<Settings> const& settings,
    PageSelectionAccessor const& page_selection_accessor)
    : m_ptrSettings(settings)
    , m_pageParams(Dependencies())
    , m_ignoreSignalsFromUiControls(0)
    , m_pageSelectionAccessor(page_selection_accessor)
{
    using namespace dewarping;

    ui.setupUi(this);
    setupDistortionTypeButtons();

    // Rotation angle UI.
    ui.angleSpinBox->setSuffix(QChar(0x00B0)); // the degree symbol
    ui.angleSpinBox->setRange(-MAX_ANGLE, MAX_ANGLE);
    ui.angleSpinBox->adjustSize();
    setSpinBoxUnknownState();
    connect(
        ui.typePanelEmpty, SIGNAL(clicked(bool)),
        this, SLOT(typePanelToggled(bool))
    );
    connect(
        ui.typePanel, SIGNAL(clicked(bool)),
        this, SLOT(typePanelToggled(bool))
    );
    connect(
        ui.autoManualPanelEmpty, SIGNAL(clicked(bool)),
        this, SLOT(autoManualPanelToggled(bool))
    );
    connect(
        ui.autoManualPanel, SIGNAL(clicked(bool)),
        this, SLOT(autoManualPanelToggled(bool))
    );
    connect(
        ui.sourcePanelEmpty, SIGNAL(clicked(bool)),
        this, SLOT(sourcePanelToggled(bool))
    );
    connect(
        ui.sourcePanel, SIGNAL(clicked(bool)),
        this, SLOT(sourcePanelToggled(bool))
    );
    connect(
        ui.photoCheckBox, SIGNAL(clicked(bool)),
        this, SLOT(photoToggled(bool))
    );
    connect(
        ui.fovSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(fovSpinBoxChanged(double))
    );
    connect(
        ui.applySourceBtn, SIGNAL(applyRequested(bool)),
        SLOT(showApplySourceDialog(bool))
    );
    connect(
        ui.rotationPanelEmpty, SIGNAL(clicked(bool)),
        this, SLOT(rotationPanelToggled(bool))
    );
    connect(
        ui.rotationPanel, SIGNAL(clicked(bool)),
        this, SLOT(rotationPanelToggled(bool))
    );
    connect(
        ui.angleSpinBox, SIGNAL(valueChanged(double)),
        this, SLOT(spinBoxValueChanged(double))
    );
    connect(
        ui.correctionPanelEmpty, SIGNAL(clicked(bool)),
        this, SLOT(correctionPanelToggled(bool))
    );
    connect(
        ui.correctionPanel, SIGNAL(clicked(bool)),
        this, SLOT(correctionPanelToggled(bool))
    );

    // Depth perception UI.
    ui.depthPerceptionSlider->setMinimum(
        depthPerceptionToSlider(DepthPerception::minValue())
    );
    ui.depthPerceptionSlider->setMaximum(
        depthPerceptionToSlider(DepthPerception::maxValue())
    );
    connect(
        ui.depthPerceptionSlider, SIGNAL(valueChanged(int)),
        SLOT(depthPerceptionSliderMoved(int))
    );
    connect(
        ui.depthPerceptionSlider, SIGNAL(sliderReleased()),
        SLOT(depthPerceptionSliderReleased())
    );
    ui.correctCurvesSlider->setMinimum(
        depthPerceptionToSlider(DepthPerception::minValue())
    );
    ui.correctCurvesSlider->setMaximum(
        depthPerceptionToSlider(DepthPerception::maxValue())
    );
    connect(
        ui.correctCurvesSlider, SIGNAL(valueChanged(int)),
        SLOT(correctCurvesSliderMoved(int))
    );
    connect(
        ui.correctCurvesSlider, SIGNAL(sliderReleased()),
        SLOT(correctCurvesSliderReleased())
    );
    ui.correctAngleSlider->setMinimum(
        depthPerceptionToSlider(DepthPerception::minValue())
    );
    ui.correctAngleSlider->setMaximum(
        depthPerceptionToSlider(DepthPerception::maxValue())
    );
    connect(
        ui.correctAngleSlider, SIGNAL(valueChanged(int)),
        SLOT(correctAngleSliderMoved(int))
    );
    connect(
        ui.correctAngleSlider, SIGNAL(sliderReleased()),
        SLOT(correctAngleSliderReleased())
    );
    connect(
        ui.applyDepthPerceptionBtn, SIGNAL(applyRequested(bool)),
        SLOT(showApplyDepthPerceptionDialog(bool))
    );

    // Distortion type UI.
    connect(
        ui.noDistortionButton, SIGNAL(toggled(bool)),
        SLOT(noDistortionToggled(bool))
    );
    connect(
        ui.rotationDistortionButton, SIGNAL(toggled(bool)),
        SLOT(rotationDistortionToggled(bool))
    );
    connect(
        ui.perspectiveDistortionButton, SIGNAL(toggled(bool)),
        SLOT(perspectiveDistortionToggled(bool))
    );
    connect(
        ui.warpDistortionButton, SIGNAL(toggled(bool)),
        SLOT(warpDistortionToggled(bool))
    );
    connect(
        ui.applyDistortionTypeBtn, SIGNAL(applyRequested(bool)),
        this, SLOT(showApplyDistortionTypeDialog(bool))
    );

    // Auto / Manual mode.
    connect(ui.autoBtn, SIGNAL(toggled(bool)), this, SLOT(modeChanged(bool)));

}

OptionsWidget::~OptionsWidget()
{
}

bool OptionsWidget::disconnectAll(void)
{
    bool result = true;

    if(!FilterOptionsWidget::disconnectAll()) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::manualDeskewAngleSet(double)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::depthPerceptionSetByUser(double)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::correctCurvesSetByUser(double)), 0, 0)) result = false;
    if(!disconnect(this, SIGNAL(OptionsWidget::correctAngleSetByUser(double)), 0, 0)) result = false;

    return result;
}

void
OptionsWidget::typePanelToggled(bool const checked)
{
    ui.typePanelEmpty->setVisible(!checked);
    ui.typePanelEmpty->setChecked(checked);
    ui.typePanel->setVisible(checked);
    ui.typePanel->setChecked(checked);
}

void
OptionsWidget::autoManualPanelToggled(bool const checked)
{
    ui.autoManualPanelEmpty->setVisible(!checked);
    ui.autoManualPanelEmpty->setChecked(checked);
    ui.autoManualPanel->setVisible(checked);
    ui.autoManualPanel->setChecked(checked);
}

void
OptionsWidget::sourcePanelToggled(bool const checked)
{
    ui.sourcePanelEmpty->setVisible(!checked);
    ui.sourcePanelEmpty->setChecked(checked);
    ui.sourcePanel->setVisible(checked);
    ui.sourcePanel->setChecked(checked);
}

void
OptionsWidget::rotationPanelToggled(bool const checked)
{
    ui.rotationPanelEmpty->setVisible(!checked);
    ui.rotationPanelEmpty->setChecked(checked);
    ui.rotationPanel->setVisible(checked);
    ui.rotationPanel->setChecked(checked);
}

void
OptionsWidget::correctionPanelToggled(bool const checked)
{
    ui.correctionPanelEmpty->setVisible(!checked);
    ui.correctionPanelEmpty->setChecked(checked);
    ui.correctionPanel->setVisible(checked);
    ui.correctionPanel->setChecked(checked);
}

void
OptionsWidget::showApplyDistortionTypeDialog(bool const to_selected_pages)
{
    QAbstractButton* btn = m_distortionTypeButtons[m_pageParams.distortionType().get()];
    QPixmap pixmap = btn->icon().pixmap(btn->iconSize(), QIcon::Active, QIcon::On);

    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Apply Distortion Type"));
    dialog->setPixmap(pixmap);

    connect(
        dialog, SIGNAL(appliedTo(std::set<PageId> const&)),
        this, SLOT(distortionTypeAppliedTo(std::set<PageId> const&))
    );
    connect(
        dialog, SIGNAL(appliedToAllPages(std::set<PageId> const&)),
        this, SLOT(distortionTypeAppliedToAllPages(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::distortionTypeAppliedTo(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    m_ptrSettings->setDistortionType(pages, m_pageParams.distortionType());

    BOOST_FOREACH(PageId const& page_id, pages)
    {
        emit invalidateThumbnail(page_id);
    }
}

void
OptionsWidget::distortionTypeAppliedToAllPages(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    m_ptrSettings->setDistortionType(pages, m_pageParams.distortionType());

    emit invalidateAllThumbnails();
}

void
OptionsWidget::showApplyDepthPerceptionDialog(bool const to_selected_pages)
{
    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Apply Depth Perception"));

    connect(
        dialog, SIGNAL(appliedTo(std::set<PageId> const&)),
        this, SLOT(depthPerceptionAppliedTo(std::set<PageId> const&))
    );
    connect(
        dialog, SIGNAL(appliedToAllPages(std::set<PageId> const&)),
        this, SLOT(depthPerceptionAppliedToAllPages(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::depthPerceptionAppliedTo(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    m_ptrSettings->setDepthPerception(pages, m_pageParams.getParamsDewarping().depthPerception());
    m_ptrSettings->setCorrectCurves(pages, m_pageParams.getParamsDewarping().correctCurves());
    m_ptrSettings->setCorrectAngle(pages, m_pageParams.getParamsDewarping().correctAngle());

    for (PageId const& page_id : pages)
    {
        emit invalidateThumbnail(page_id);
    }
}

void
OptionsWidget::depthPerceptionAppliedToAllPages(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    m_ptrSettings->setDepthPerception(pages, m_pageParams.getParamsDewarping().depthPerception());
    m_ptrSettings->setCorrectCurves(pages, m_pageParams.getParamsDewarping().correctCurves());
    m_ptrSettings->setCorrectAngle(pages, m_pageParams.getParamsDewarping().correctAngle());
    emit invalidateAllThumbnails();
}

void
OptionsWidget::manualDistortionModelSetExternally(
    dewarping::DistortionModel const& model)
{
    // As we reuse DewarpingView for DistortionType::PERSPECTIVE,
    // we get called both in dewarping and perspective modes.
    if (m_pageParams.distortionType() == DistortionType::WARP)
    {
        m_pageParams.getParamsDewarping().setDistortionModel(model);
        m_pageParams.getParamsDewarping().setMode(MODE_MANUAL);
    }
    else if (m_pageParams.distortionType() == DistortionType::PERSPECTIVE)
    {
        m_pageParams.getParamsPerspective().setCorner(
            ParamsPerspective::TOP_LEFT, model.topCurve().polyline().front()
        );
        m_pageParams.getParamsPerspective().setCorner(
            ParamsPerspective::TOP_RIGHT, model.topCurve().polyline().back()
        );
        m_pageParams.getParamsPerspective().setCorner(
            ParamsPerspective::BOTTOM_LEFT, model.bottomCurve().polyline().front()
        );
        m_pageParams.getParamsPerspective().setCorner(
            ParamsPerspective::BOTTOM_RIGHT, model.bottomCurve().polyline().back()
        );
        m_pageParams.getParamsPerspective().setMode(MODE_MANUAL);
    }
    else
    {
        assert(!"unreachable");
    }

    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    updateModeIndication(MODE_MANUAL);
    emit invalidateThumbnail(m_pageId);
}

void
OptionsWidget::manualDeskewAngleSetExternally(double const degrees)
{
    m_pageParams.getParamsRotation().setCompensationAngleDeg(degrees);
    m_pageParams.getParamsRotation().setMode(MODE_MANUAL);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);

    updateModeIndication(MODE_MANUAL);
    setSpinBoxKnownState(degreesToSpinBox(degrees));

    emit invalidateThumbnail(m_pageId);
}

bool
OptionsWidget::event(QEvent* event)
{
    bool result = FilterOptionsWidget::event(event);

    if (event->type() == QEvent::StyleChange)
    {
        setupDistortionTypeButtons();
    }

    return result;
}

void
OptionsWidget::preUpdateUI(PageId const& page_id, DistortionType const& distortion_type)
{
    ScopedIncDec<int> guard(m_ignoreSignalsFromUiControls);

    m_pageId = page_id;
    m_pageParams.setDistortionType(distortion_type);

    setupUiForDistortionType(distortion_type);
    hideDistortionDependentUiElements();
}

void
OptionsWidget::postUpdateUI(Params const& page_params)
{
    ScopedIncDec<int> guard(m_ignoreSignalsFromUiControls);

    m_pageParams = page_params;
    ui.autoBtn->setEnabled(true);
    ui.manualBtn->setEnabled(true);
    updateModeIndication(page_params.mode());

    setupUiForDistortionType(page_params.distortionType());

    if ((page_params.distortionType() == DistortionType::WARP) || (page_params.distortionType() == DistortionType::PERSPECTIVE))
    {
        bool const photo = page_params.getParamsSource().photo();
        ui.photoCheckBox->setChecked(photo);
        double const fov = page_params.getParamsSource().fov();
        ui.fovSpinBox->setValue(fov);
        ui.fovSpinBox->setEnabled(photo);
    }

    if (page_params.distortionType() == DistortionType::ROTATION)
    {
        double const angle = page_params.getParamsRotation().compensationAngleDeg();
        setSpinBoxKnownState(degreesToSpinBox(angle));
    }
    else if (page_params.distortionType() == DistortionType::WARP)
    {
        double const depth_perception = page_params.getParamsDewarping().depthPerception().value();
        ui.depthPerceptionSlider->setValue(depthPerceptionToSlider(depth_perception));
        double const correct_curves = page_params.getParamsDewarping().correctCurves().value();
        ui.correctCurvesSlider->setValue(depthPerceptionToSlider(correct_curves));
        double const correct_angle = page_params.getParamsDewarping().correctAngle().value();
        ui.correctAngleSlider->setValue(depthPerceptionToSlider(correct_angle));
    }
}

void
OptionsWidget::noDistortionToggled(bool checked)
{
    if (!checked || m_ignoreSignalsFromUiControls)
    {
        return;
    }

    m_pageParams.setDistortionType(DistortionType::NONE);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    setupUiForDistortionType(DistortionType::NONE);
    emit reloadRequested();
}

void
OptionsWidget::rotationDistortionToggled(bool checked)
{
    if (!checked || m_ignoreSignalsFromUiControls)
    {
        return;
    }

    m_pageParams.setDistortionType(DistortionType::ROTATION);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    setupUiForDistortionType(DistortionType::ROTATION);
    emit reloadRequested();
}

void
OptionsWidget::perspectiveDistortionToggled(bool checked)
{
    if (!checked || m_ignoreSignalsFromUiControls)
    {
        return;
    }

    m_pageParams.setDistortionType(DistortionType::PERSPECTIVE);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    setupUiForDistortionType(DistortionType::PERSPECTIVE);
    emit reloadRequested();
}

void
OptionsWidget::warpDistortionToggled(bool checked)
{
    if (!checked || m_ignoreSignalsFromUiControls)
    {
        return;
    }

    m_pageParams.setDistortionType(DistortionType::WARP);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    setupUiForDistortionType(DistortionType::WARP);
    emit reloadRequested();
}

void
OptionsWidget::photoToggled(bool const checked)
{
    if (m_ignoreSignalsFromUiControls)
    {
        return;
    }

    m_pageParams.getParamsSource().setPhoto(checked);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    ui.fovSpinBox->setEnabled(checked);
}

void
OptionsWidget::fovSpinBoxChanged(double const value)
{
    if (m_ignoreSignalsFromUiControls)
    {
        return;
    }

    m_pageParams.getParamsSource().setFov(value);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
}

void
OptionsWidget::showApplySourceDialog(bool const to_selected_pages)
{
    ApplyDialog* dialog = new ApplyDialog(
        this, m_pageId, m_pageSelectionAccessor
    );
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Apply Source"));

    connect(
        dialog, SIGNAL(appliedTo(std::set<PageId> const&)),
        this, SLOT(sourceAppliedTo(std::set<PageId> const&))
    );
    connect(
        dialog, SIGNAL(appliedToAllPages(std::set<PageId> const&)),
        this, SLOT(sourceAppliedTo(std::set<PageId> const&))
    );
    if (!to_selected_pages || !dialog->applyToSelectedPages())
    {
        dialog->show();
    }
}

void
OptionsWidget::sourceAppliedTo(std::set<PageId> const& pages)
{
    if (pages.empty())
    {
        return;
    }

    m_ptrSettings->setSource(pages, m_pageParams.getParamsSource());
}

void
OptionsWidget::spinBoxValueChanged(double const value)
{
    if (m_ignoreSignalsFromUiControls)
    {
        return;
    }

    double const degrees = spinBoxToDegrees(value);
    m_pageParams.getParamsRotation().setCompensationAngleDeg(degrees);
    m_pageParams.getParamsRotation().setMode(MODE_MANUAL);

    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    updateModeIndication(MODE_MANUAL);

    emit manualDeskewAngleSet(degrees);
    emit invalidateThumbnail(m_pageId);
}

void
OptionsWidget::modeChanged(bool const auto_mode)
{
    if (m_ignoreSignalsFromUiControls)
    {
        return;
    }

    switch (m_pageParams.distortionType().get())
    {
    case DistortionType::NONE:
        break;
    case DistortionType::ROTATION:
        if (auto_mode)
        {
            m_pageParams.getParamsRotation().invalidate();
        }
        else
        {
            m_pageParams.getParamsRotation().setMode(MODE_MANUAL);
        }
        break;
    case DistortionType::PERSPECTIVE:
        if (auto_mode)
        {
            m_pageParams.getParamsPerspective().invalidate();
        }
        else
        {
            m_pageParams.getParamsPerspective().setMode(MODE_MANUAL);
        }
        break;
    case DistortionType::WARP:
        if (auto_mode)
        {
            m_pageParams.getParamsDewarping().invalidate();
        }
        else
        {
            m_pageParams.getParamsDewarping().setMode(MODE_MANUAL);
        }
        break;
    }

    m_ptrSettings->setPageParams(m_pageId, m_pageParams);
    if (auto_mode)
    {
        emit reloadRequested();
    }
}

void
OptionsWidget::depthPerceptionSliderMoved(int value)
{
    if (m_ignoreSignalsFromUiControls)
    {
        return;
    }

    double const depth_perception = sliderToDepthPerception(value);
    m_pageParams.getParamsDewarping().setDepthPerception(depth_perception);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);

    emit depthPerceptionSetByUser(depth_perception);

    if (!ui.depthPerceptionSlider->isSliderDown())
    {
        emit invalidateThumbnail(m_pageId);
    }
}

void
OptionsWidget::depthPerceptionSliderReleased()
{
    emit invalidateThumbnail(m_pageId);
}

void
OptionsWidget::correctCurvesSliderMoved(int value)
{
    if (m_ignoreSignalsFromUiControls)
    {
        return;
    }

    double const correct_curves = sliderToDepthPerception(value);
    m_pageParams.getParamsDewarping().setCorrectCurves(correct_curves);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);

    emit correctCurvesSetByUser(correct_curves);

    if (!ui.correctCurvesSlider->isSliderDown())
    {
        emit invalidateThumbnail(m_pageId);
    }
}

void
OptionsWidget::correctCurvesSliderReleased()
{
    emit invalidateThumbnail(m_pageId);
}

void
OptionsWidget::correctAngleSliderMoved(int value)
{
    if (m_ignoreSignalsFromUiControls)
    {
        return;
    }

    double const correct_angle = sliderToDepthPerception(value);
    m_pageParams.getParamsDewarping().setCorrectAngle(correct_angle);
    m_ptrSettings->setPageParams(m_pageId, m_pageParams);

    emit correctAngleSetByUser(correct_angle);

    if (!ui.correctAngleSlider->isSliderDown())
    {
        emit invalidateThumbnail(m_pageId);
    }
}

void
OptionsWidget::correctAngleSliderReleased()
{
    emit invalidateThumbnail(m_pageId);
}

void
OptionsWidget::setupDistortionTypeButtons()
{
    static_assert(
        DistortionType::LAST + 1 - DistortionType::FIRST == 4,
        "Unexpected number of distortion types"
    );
    m_distortionTypeButtons[DistortionType::NONE] = ui.noDistortionButton;
    m_distortionTypeButtons[DistortionType::ROTATION] = ui.rotationDistortionButton;
    m_distortionTypeButtons[DistortionType::PERSPECTIVE] = ui.perspectiveDistortionButton;
    m_distortionTypeButtons[DistortionType::WARP] = ui.warpDistortionButton;

    char const* resource_names[DistortionType::LAST + 1];
    resource_names[DistortionType::NONE] = ":/icons/distortion-none.png";
    resource_names[DistortionType::ROTATION] = ":/icons/distortion-rotation.png";
    resource_names[DistortionType::PERSPECTIVE] = ":/icons/distortion-perspective.png";
    resource_names[DistortionType::WARP] = ":/icons/distortion-warp.png";

    // Take the "highlight" color from palette and whiten it quite a bit.
    QColor selected_color(QApplication::palette().color(QPalette::Active, QPalette::Highlight).toHsl());
    selected_color.setHsl(selected_color.hslHue(), selected_color.hslSaturation(), 230);

    for (int i = DistortionType::FIRST; i <= DistortionType::LAST; ++i)
    {
        // The files on disk are black on transparent background.
        QPixmap black_on_transparent(resource_names[i]);

        QPixmap unselected(black_on_transparent.size());
        unselected.fill(Qt::white);
        QPainter(&unselected).drawPixmap(0, 0, black_on_transparent);

        QPixmap selected(black_on_transparent.size());
        selected.fill(selected_color);
        QPainter(&selected).drawPixmap(0, 0, black_on_transparent);

        QIcon icon;
        icon.addPixmap(unselected, QIcon::Active, QIcon::Off);
        icon.addPixmap(selected, QIcon::Active, QIcon::On);
        m_distortionTypeButtons[i]->setIcon(icon);
    }
}

void
OptionsWidget::hideDistortionDependentUiElements()
{
    ui.autoManualPanelEmpty->setVisible(false);
    ui.autoManualPanel->setVisible(false);
    ui.rotationPanelEmpty->setVisible(false);
    ui.rotationPanel->setVisible(false);
    ui.sourcePanelEmpty->setVisible(false);
    ui.sourcePanel->setVisible(false);
    ui.correctionPanelEmpty->setVisible(false);
    ui.correctionPanel->setVisible(false);
}

void
OptionsWidget::setupUiForDistortionType(DistortionType::Type type)
{
    ScopedIncDec<int> guard(m_ignoreSignalsFromUiControls);

    m_distortionTypeButtons[type]->setChecked(true);

    if (type != DistortionType::NONE)
    {
        ui.autoManualPanelEmpty->setVisible(!ui.autoManualPanel->isChecked());
        ui.autoManualPanel->setVisible(ui.autoManualPanel->isChecked());
    }
    else
    {
        ui.autoManualPanelEmpty->setVisible(false);
        ui.autoManualPanel->setVisible(false);
    }
    if (type == DistortionType::ROTATION)
    {
        ui.rotationPanelEmpty->setVisible(!ui.rotationPanel->isChecked());
        ui.rotationPanel->setVisible(ui.rotationPanel->isChecked());
    }
    else
    {
        ui.rotationPanelEmpty->setVisible(false);
        ui.rotationPanel->setVisible(false);
    }
    if ((type == DistortionType::PERSPECTIVE) || (type == DistortionType::WARP))
    {
        ui.sourcePanelEmpty->setVisible(!ui.sourcePanel->isChecked());
        ui.sourcePanel->setVisible(ui.sourcePanel->isChecked());
    }
    else
    {
        ui.sourcePanelEmpty->setVisible(false);
        ui.sourcePanel->setVisible(false);
    }
    if (type == DistortionType::WARP)
    {
        ui.correctionPanelEmpty->setVisible(!ui.correctionPanel->isChecked());
        ui.correctionPanel->setVisible(ui.correctionPanel->isChecked());
    }
    else
    {
        ui.correctionPanelEmpty->setVisible(false);
        ui.correctionPanel->setVisible(false);
    }
}

void
OptionsWidget::updateModeIndication(AutoManualMode const mode)
{
    ScopedIncDec<int> guard(m_ignoreSignalsFromUiControls);

    if (mode == MODE_AUTO)
    {
        ui.autoBtn->setChecked(true);
    }
    else
    {
        ui.manualBtn->setChecked(true);
    }
}

void
OptionsWidget::setSpinBoxUnknownState()
{
    ScopedIncDec<int> guard(m_ignoreSignalsFromUiControls);

    ui.angleSpinBox->setSpecialValueText("?");
    ui.angleSpinBox->setAlignment(Qt::AlignHCenter|Qt::AlignVCenter);
    ui.angleSpinBox->setValue(ui.angleSpinBox->minimum());
    ui.angleSpinBox->setEnabled(false);
}

void
OptionsWidget::setSpinBoxKnownState(double const angle)
{
    ScopedIncDec<int> guard(m_ignoreSignalsFromUiControls);

    ui.angleSpinBox->setSpecialValueText("");
    ui.angleSpinBox->setValue(angle);

    // Right alignment doesn't work correctly, so we use the left one.
    ui.angleSpinBox->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    ui.angleSpinBox->setEnabled(true);
}

double
OptionsWidget::spinBoxToDegrees(double const sb_value)
{
    // The spin box shows the angle in a usual geometric way,
    // with positive angles going counter-clockwise.
    // Internally, we operate with angles going clockwise,
    // because the Y axis points downwards in computer graphics.
    return -sb_value;
}

double
OptionsWidget::degreesToSpinBox(double const degrees)
{
    // See above.
    return -degrees;
}

int
OptionsWidget::depthPerceptionToSlider(double depth_perception)
{
    return qRound(depth_perception * 50.0 + 100.0);
}

double
OptionsWidget::sliderToDepthPerception(int slider_value)
{
    return (slider_value - 100.0) / 50.0;
}

} // namespace deskew
