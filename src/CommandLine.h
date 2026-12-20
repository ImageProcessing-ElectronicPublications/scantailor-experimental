/*
    Scan Tailor - Interactive post-processing tool for scanned pages.

    CommandLine - Interface for ScanTailor's parameters provided on CL.
    Copyright (C) 2011 Petr Kovar <pejuko@gmail.com>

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

#ifndef COMMANDLINE_H_
#define COMMANDLINE_H_

#include <QMap>
#include <QRectF>
#include <QStringList>

#include "dewarping/DepthPerception.h"
#include "stages/page_split/LayoutType.h"
#include "stages/output/ColorParams.h"
#include "stages/output/DespeckleLevel.h"
#include "stages/deskew/DewarpingMode.h"
#include "stages/page_layout/Alignment.h"
#include "stages/page_layout/MatchSizeMode.h"
#include "ImageFileInfo.h"
#include "RelativeMargins.h"
#include "Despeckle.h"

/**
 * CommandLine is a singleton simulation.
 * use CommandLine::get() to get access to global class
 * use CommandLine::set(CommandLine const&) to set the global class
 */
class CommandLine
{
    // Member-wise copying is OK.
public:
    enum Orientation {TOP, LEFT, RIGHT, UPSIDEDOWN};

    static CommandLine const& get()
    {
        return m_globalInstance;
    }
    static void set(CommandLine const& cl);

    CommandLine(QStringList const& argv, bool g=true) : m_gui(g), m_global(false), m_error(false)
    {
        CommandLine::parseCli(argv);
        m_deskewAngle = fetchDeskewAngle();
        m_threshold = fetchThreshold();
    }

    bool isGui() const
    {
        return m_gui;
    }
    bool isVerbose() const
    {
        return contains("verbose");
    }
    bool isJsonProgress() const
    {
        return contains("json-progress");
    }
    bool isError() const
    {
        return m_error;
    }

    std::vector<ImageFileInfo> const& images() const
    {
        return m_images;
    }
    QString const& outputDirectory() const
    {
        return m_outputDirectory;
    }
    QString const& projectFile() const
    {
        return m_projectFile;
    }
    QString const& outputProjectFile() const
    {
        return m_outputProjectFile;
    }

    bool hasMargins() const;
    bool hasAlignment() const;
    bool hasScalingFactor() const
    {
        return contains("scaling-factor");
    }

    bool hasThreads() const
    {
        return m_options.contains("threads");
    }
    QString threads() const
    {
        return m_options.value("threads");
    }
    bool hasHelp() const
    {
        return contains("help");
    }
    bool hasOutputProject() const
    {
        return !m_outputProjectFile.isEmpty();
    }
    bool isProjectSaveRequested() const
    {
        return contains("save-project");
    }
    // The option without a value, or with an empty value, is an error that main() reports.
    bool renderPreviewGiven() const
    {
        return contains("render-preview");
    }
    bool hasRenderPreview() const
    {
        return contains("render-preview") && !m_options["render-preview"].isEmpty();
    }
    QString getRenderPreviewDirectory() const
    {
        return m_options.value("render-preview");
    }
    bool hasRenderPreviewSize() const
    {
        return contains("render-preview-size");
    }
    int getRenderPreviewSize() const
    {
        return hasRenderPreviewSize() ? m_options.value("render-preview-size").toInt() : 1200;
    }
    bool hasPages() const
    {
        return contains("pages");
    }
    QString pages() const
    {
        return m_options.value("pages");
    }
    bool hasLayout() const
    {
        return contains("layout");
    }
    bool hasLayoutDirection() const
    {
        return contains("layout-direction");
    }
    bool hasStartFilterIdx() const
    {
        return contains("start-filter");
    }
    bool hasEndFilterIdx() const
    {
        return contains("end-filter");
    }
    bool hasOrientation() const
    {
        return contains("orientation");
    }
    bool hasDeskewAngle() const
    {
        return contains("rotate");
    }
    bool hasDeskew() const
    {
        return contains("deskew");
    }
    bool isDeskewManual() const
    {
        return m_options.value("deskew").toLower() == "manual";
    }
    bool hasContentRect() const
    {
        return contains("content-box");
    }
    bool isContentDetectionEnabled() const
    {
        return !contains("disable-content-detection");
    }
    bool hasContentText() const
    {
        return !contains("disable-content-text-mask");
    }
    bool hasMatchLayout() const
    {
        return contains("match-layout");
    }
    bool hasMatchLayoutTolerance() const
    {
        return contains("match-layout-tolerance");
    }
    bool hasColorMode() const
    {
        return contains("color-mode");
    }
    bool hasWhiteMargins() const
    {
        return contains("white-margins");
    }
    bool hasNormalizeIllumination() const
    {
        return contains("normalize-illumination");
    }
    bool hasThreshold() const
    {
        return contains("threshold");
    }
    bool hasDespeckle() const
    {
        return contains("despeckle");
    }
    bool hasDewarping() const
    {
        return contains("dewarping");
    }
    bool hasDepthPerception() const
    {
        return contains("depth-perception");
    }
    bool hasGrayscaleFirst() const
    {
        return contains("grayscale-first");
    }
    bool hasTiffCompression() const
    {
        return contains("tiff-compression");
    }
    bool hasTiffCompressionNonBW() const
    {
        return contains("tiff-compression-non-bw");
    }

    page_split::LayoutType getLayout() const
    {
        return m_layoutType;
    }
    Qt::LayoutDirection getLayoutDirection() const
    {
        return m_layoutDirection;
    }
    output::ColorParams::ColorMode getColorMode() const
    {
        return m_colorMode;
    }
    // The page keeps each margin and alignment value that the user did not give.
    RelativeMargins applyMargins(RelativeMargins margins) const;
    page_layout::Alignment applyAlignment(page_layout::Alignment alignment) const;
    Despeckle::Level getContentDetection() const
    {
        return m_contentDetection;
    }
    QRectF getContentRect() const
    {
        return m_contentRect;
    }
    page_layout::MatchSizeMode getMatchLayout() const
    {
        return m_matchLayout;
    }
    double getMatchLayoutTolerance() const
    {
        return m_matchLayoutTolerance;
    }
    Orientation getOrientation() const
    {
        return m_orientation;
    }
    int getThreshold() const
    {
        return m_threshold;
    }
    double getDeskewAngle() const
    {
        return m_deskewAngle;
    }
    int getStartFilterIdx() const
    {
        return m_startFilterIdx;
    }
    int getEndFilterIdx() const
    {
        return m_endFilterIdx;
    }
    deskew::DewarpingMode getDewarpingMode() const
    {
        return m_dewarpingMode;
    }
    output::DespeckleLevel getDespeckleLevel() const
    {
        return m_despeckleLevel;
    }
    double getScalingFactor() const
    {
        return m_scalingFactor;
    }
    // The value is a libtiff compression code, or 0 for the default of the TIFF writer.
    int getTiffCompression() const
    {
        return m_tiffCompression;
    }
    int getTiffCompressionNonBW() const
    {
        return m_tiffCompressionNonBW;
    }
    dewarping::DepthPerception getDepthPerception() const
    {
        return m_depthPerception;
    }
    double getNormalizeIllumination() const
    {
        return m_normalizeCoef;
    }
    bool getGrayscaleFirst() const
    {
        return m_grayscaleFirst;
    }

    bool help()
    {
        return m_options.contains("help");
    }
    void printHelp();

private:
    CommandLine() : m_gui(true), m_global(false), m_error(false) {}

    static CommandLine m_globalInstance;

    bool m_gui;
    bool m_global;
    bool m_error;

    bool isGlobal()
    {
        return m_global;
    }
    void setGlobal()
    {
        m_global = true;
    }

    bool contains(QString const& key) const
    {
        return m_options.contains(key);
    }

    QMap<QString, QString> m_options;
    QString m_projectFile;
    QString m_outputProjectFile;
    std::vector<QFileInfo> m_files;
    std::vector<ImageFileInfo> m_images;
    QString m_outputDirectory;

    page_split::LayoutType m_layoutType;
    Qt::LayoutDirection m_layoutDirection;
    output::ColorParams::ColorMode m_colorMode;
    Despeckle::Level m_contentDetection;
    QRectF m_contentRect;
    page_layout::MatchSizeMode m_matchLayout;
    double m_matchLayoutTolerance;
    Orientation m_orientation;
    int m_threshold;
    double m_deskewAngle;
    int m_startFilterIdx;
    int m_endFilterIdx;
    deskew::DewarpingMode m_dewarpingMode;
    output::DespeckleLevel m_despeckleLevel;
    double m_scalingFactor;
    int m_tiffCompression = 0;
    int m_tiffCompressionNonBW = 0;
    dewarping::DepthPerception m_depthPerception;
    double m_normalizeCoef;
    bool m_grayscaleFirst;

    void parseCli(QStringList const& argv);
    void addImage(QString const& path);
    void setup();
    page_split::LayoutType fetchLayoutType();
    output::ColorParams::ColorMode fetchColorMode();
    Qt::LayoutDirection fetchLayoutDirection();
    Despeckle::Level fetchContentDetection();
    QRectF fetchContentRect();
    page_layout::MatchSizeMode fetchMatchLayout();
    double fetchMatchLayoutTolerance();
    Orientation fetchOrientation();
    QString fetchOutputProjectFile();
    int fetchThreshold();
    double fetchDeskewAngle();
    int fetchStartFilterIdx();
    int fetchEndFilterIdx();
    deskew::DewarpingMode fetchDewarpingMode();
    output::DespeckleLevel fetchDespeckleLevel();
    double fetchScalingFactor();
    int fetchTiffCompression(QString const& key);
    dewarping::DepthPerception fetchDepthPerception();
    double fetchNormalizeIllumination();
    bool fetchGrayscaleFirst();
};

#endif
