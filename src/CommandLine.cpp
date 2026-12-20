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

#include <cstdlib>
#include <assert.h>
#include <iostream>

#include <QDir>
#include <QMap>
#include <QRegularExpression>
#include <QStringList>

#include "ImageId.h"
#include "version.h"
#include "CommandLine.h"
#include "ImageFileInfo.h"
#include "ImageMetadata.h"
#include "stages/page_split/LayoutType.h"
#include "stages/page_layout/Settings.h"
#include "stages/output/Settings.h"
#include "RelativeMargins.h"
#include "Despeckle.h"


CommandLine CommandLine::m_globalInstance;


void
CommandLine::set(CommandLine const& cl)
{
    assert(!m_globalInstance.isGlobal());

    m_globalInstance = cl;
    m_globalInstance.setGlobal();
}


void
CommandLine::parseCli(QStringList const& argv)
{
    QRegularExpression rx("^--([^=]+)=(.*)$");
    QRegularExpression rx_switch("^--([^=]+)$");
    QRegularExpression rx_short("^-([^=]+)=(.*)$");
    QRegularExpression rx_short_switch("^-([^=]+)$");
    QRegularExpression rx_project(".*\\.ScanTailor$", QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch rx_match;
    QRegularExpressionMatch rx_switch_match;
    QRegularExpressionMatch rx_short_match;
    QRegularExpressionMatch rx_short_switch_match;
    QRegularExpressionMatch rx_project_match;

    QMap<QString, QString> shortMap;
    shortMap["h"] = "help";
    shortMap["help"] = "help";
    shortMap["v"] = "verbose";
    shortMap["l"] = "layout";
    shortMap["ld"] = "layout-direction";
    shortMap["o"] = "output-project";
    shortMap["j"] = "threads";

    // skip first argument (scantailor)
    for (int i=1; i<argv.size(); i++)
    {
#ifdef DEBUG_CLI
        std::cout << "arg[" << i << "]=" << argv[i].toAscii().constData() << "\n";
#endif
        if ((rx_match = rx.match(argv[i])).hasMatch())
        {
            // option with a value
            m_options[rx_match.captured(1)] = rx_match.captured(2);
        }
        else if ((rx_switch_match = rx_switch.match(argv[i])).hasMatch())
        {
            // option without value
            m_options[rx_switch_match.captured(1)] = "true";
        }
        else if ((rx_short_match = rx_short.match(argv[i])).hasMatch())
        {
            // option with a value
            QString key = shortMap[rx_short_match.captured(1)];
            m_options[key] = rx_short_match.captured(2);
        }
        else if ((rx_short_switch_match = rx_short_switch.match(argv[i])).hasMatch())
        {
            QString key = shortMap[rx_short_switch_match.captured(1)];
            if (key == "") continue;
            m_options[key] = "true";
        }
        else if ((rx_project_match = rx_project.match(argv[i])).hasMatch())
        {
            // project file
            CommandLine::m_projectFile = argv[i];
        }
        else
        {
            // handle input images and output directory
            QFileInfo file(argv[i]);
            if (i==(argv.size()-1))
            {
                // output directory
                if (file.isDir())
                {
                    CommandLine::m_outputDirectory = file.filePath();
                }
                else
                {
                    std::cout << "Error: Last argument must be an existing directory" << "\n";
                    exit(1);
                }
            }
            else if (file.filePath() == "-")
            {
                // file names from stdin
                std::string fname;
                while (! std::cin.eof())
                {
                    std::cin >> fname;
                    addImage(fname.c_str());
                }
            }
            else if (file.isDir())
            {
                // add all files from given directory as images
                QDir dir(argv[i]);
                QStringList files = dir.entryList(QDir::Files, QDir::Name);
                for (int f=0; f<files.count(); f++)
                {
                    addImage(dir.filePath(files[f]));
                }
            }
            else
            {
                // argument is image
                addImage(file.filePath());
            }
        }
    }

    setup();

#ifdef DEBUG_CLI
    QStringList params = m_options.keys();
    for (int i=0; i<params.size(); i++)
    {
        std::cout << params[i].toAscii().constData() << "=" << m_options[params[i]].toAscii().constData() << "\n";
    }
    std::cout << "Images: " << CommandLine::m_images.size() << "\n";
#endif
}

void
CommandLine::addImage(QString const& path)
{
    QFileInfo file(path);

    // create ImageFileInfo and push to images
    ImageId const image_id(file.filePath());
    ImageMetadata metadata;
    std::vector<ImageMetadata> vMetadata;
    vMetadata.push_back(metadata);
    ImageFileInfo image_info(file, vMetadata);
    m_images.push_back(image_info);
    m_files.push_back(file);
}

void
CommandLine::setup()
{
    m_outputProjectFile = fetchOutputProjectFile();
    m_layoutType = fetchLayoutType();
    m_layoutDirection = fetchLayoutDirection();
    m_colorMode = fetchColorMode();
    m_contentDetection = fetchContentDetection();
    m_contentRect = fetchContentRect();
    m_orientation = fetchOrientation();
    m_threshold = fetchThreshold();
    m_deskewAngle = fetchDeskewAngle();
    m_startFilterIdx = fetchStartFilterIdx();
    m_endFilterIdx = fetchEndFilterIdx();
    m_despeckleLevel = fetchDespeckleLevel();
    m_scalingFactor = fetchScalingFactor();
    m_dewarpingMode = fetchDewarpingMode();
    m_depthPerception = fetchDepthPerception();
    m_normalizeCoef = fetchNormalizeIllumination();
    m_grayscaleFirst = fetchGrayscaleFirst();
}


void
CommandLine::printHelp()
{
    std::cout << "\n";
    std::cout << "Scan Tailor Experimental is a post-processing tool for scanned pages." << "\n";
    std::cout << "Version: " << VERSION << "\n";
    std::cout << "\n";
    std::cout << "ScanTailor Experimental usage: " << "\n";
    std::cout << "\t1) scantailor-experimental" << "\n";
    std::cout << "\t2) scantailor-experimental <project_file>" << "\n";
    std::cout << "\t3) scantailor-experimental-cli [options] <images|directory|-> <output_directory>" << "\n";
    std::cout << "\t4) scantailor-experimental-cli [options] <project_file> [output_directory]" << "\n";
    std::cout << "\n";
    std::cout << "1)" << "\n";
    std::cout << "\tstart ScanTailor's GUI interface" << "\n";
    std::cout << "2)" << "\n";
    std::cout << "\tstart ScanTailor's GUI interface and load project file" << "\n";
    std::cout << "3)" << "\n";
    std::cout << "\tbatch processing images from command line; no GUI" << "\n";
    std::cout << "\tfile names are collected from arguments, input directory or stdin (-)" << "\n";
    std::cout << "4)" << "\n";
    std::cout << "\tbatch processing project from command line; no GUI" << "\n";
    std::cout << "\tif output_directory is specified as last argument, it overwrites the one in project file" << "\n";
    std::cout << "\n";
    std::cout << "Options:" << "\n";
    std::cout << "\t--help, -h" << "\n";
    std::cout << "\t--verbose, -v" << "\n";
    std::cout << "\t--layout=, -l=<0|1|1.5|2>\t\t-- default: 0" << "\n";
    std::cout << "\t\t\t  0: auto detect" << "\n";
    std::cout << "\t\t\t  1: one page layout" << "\n";
    std::cout << "\t\t\t1.5: one page layout but cutting is needed" << "\n";
    std::cout << "\t\t\t  2: two page layout" << "\n";
    std::cout << "\t--layout-direction=, -ld=<lr|rl>\t-- default: lr" << "\n";
    std::cout << "\t--orientation=<left|right|upsidedown|none>\n\t\t\t\t\t\t-- default: none" << "\n";
    std::cout << "\t--rotate=<0.0...360.0>\t\t\t-- it also sets deskew to manual mode" << "\n";
    std::cout << "\t--deskew=<auto|manual>\t\t\t-- default: auto" << "\n";
    std::cout << "\t--content-detection=<cautious|normal|aggressive>\n\t\t\t\t\t\t-- default: normal" << "\n";
    std::cout << "\t--content-box=<<left_offset>x<top_offset>:<width>x<height>>" << "\n";
    std::cout << "\t\t\t\t\t\t-- if set the content detection is se to manual mode" << "\n";
    std::cout << "\t\t\t\t\t\t   example: --content-box=100x100:1500x2500" << "\n";
    std::cout << "\t--margins=<number>\t\t\t-- sets left, top, right and bottom margins in percent." << "\n";
    std::cout << "\t\t--margins-left=<number>" << "\n";
    std::cout << "\t\t--margins-right=<number>" << "\n";
    std::cout << "\t\t--margins-top=<number>" << "\n";
    std::cout << "\t\t--margins-bottom=<number>" << "\n";
    std::cout << "\t--alignment=center\t\t\t-- sets vertical and horizontal alignment to center" << "\n";
    std::cout << "\t\t--alignment-vertical=<top|center|bottom>" << "\n";
    std::cout << "\t\t--alignment-horizontal=<left|center|right>" << "\n";
    std::cout << "\t--scaling-factor=<1.0...4.0>\t\t-- output size relative to the input. default: 1.0" << "\n";
    std::cout << "\t--color-mode=<black_and_white|color_grayscale|mixed>\n\t\t\t\t\t\t-- default: black_and_white" << "\n";
    std::cout << "\t--white-margins\t\t\t\t-- default: false" << "\n";
    std::cout << "\t--normalize-illumination[=<0.0...1.0>]\t-- strength of the illumination normalization; the switch alone gives 1.0," << "\n";
    std::cout << "\t\t\t\t\t\t   0.0 turns it off. default: 1.0 (on)" << "\n";
    std::cout << "\t--grayscale-first[=<true|false>]\t-- convert the image to grayscale after the color filters," << "\n";
    std::cout << "\t\t\t\t\t\t   in color_grayscale and mixed modes; default: false. There is no auto value." << "\n";
    std::cout << "\t--threshold=<n>\t\t\t\t-- n<0 thinner, n>0 thicker; default: 0" << "\n";
    std::cout << "\t--despeckle=<off|cautious|normal|aggressive>\n\t\t\t\t\t\t-- default: normal" << "\n";
    std::cout << "\t--dewarping=<off|auto>\t\t\t-- default: off. The deskew filter (3) does the dewarping;" << "\n";
    std::cout << "\t\t\t\t\t\t   auto replaces the rotation of --rotate and --deskew." << "\n";
    std::cout << "\t--depth-perception=<0.0...4.0>\t\t-- used only on pages with dewarping; default: 2.0" << "\n";
    std::cout << "\t--start-filter=<1...6>\t\t\t-- default: 1" << "\n";
    std::cout << "\t--end-filter=<1...6>\t\t\t-- default: 6" << "\n";
    std::cout << "\t--output-project=, -o=<project_name>" << "\n";
    std::cout << "\t--threads=, -j=<n|auto>\t\t\t-- process n pages at the same time; auto: one page for each processor core;" << "\n";
    std::cout << "\t\t\t\t\t\t   each page needs its own memory; at most one page for each core. default: 1" << "\n";
    std::cout << "\t--stylesheet=<path_to_stylesheets.qss>" << "\n";
    std::cout << "\n";
}

page_split::LayoutType
CommandLine::fetchLayoutType()
{
    page_split::LayoutType lt = page_split::AUTO_LAYOUT_TYPE;

    if (!hasLayout())
        return lt;

    if (m_options["layout"] == "1")
        lt = page_split::SINGLE_PAGE_UNCUT;
    else if (m_options["layout"] == "1.5")
        lt = page_split::PAGE_PLUS_OFFCUT;
    else if (m_options["layout"] == "2")
        lt = page_split::TWO_PAGES;

    return lt;
}

Qt::LayoutDirection
CommandLine::fetchLayoutDirection()
{
    Qt::LayoutDirection l = Qt::LeftToRight;
    if (!hasLayoutDirection())
        return l;

    QString ld = m_options["layout-direction"].toLower();
    if (ld == "rl")
        l = Qt::RightToLeft;

    return l;
}

output::ColorParams::ColorMode
CommandLine::fetchColorMode()
{
    QString cm = m_options["color-mode"].toLower();

    if (cm == "color_grayscale")
        return output::ColorParams::COLOR_GRAYSCALE;
    else if (cm == "mixed")
        return output::ColorParams::MIXED;

    return output::ColorParams::BLACK_AND_WHITE;
}


RelativeMargins
CommandLine::applyMargins(RelativeMargins margins) const
{
    // The GUI shows the margins in percent, so the CLI uses the same unit.
    if (m_options.contains("margins"))
    {
        double const m = m_options["margins"].toDouble() / 100.0;
        margins.setTop(m);
        margins.setBottom(m);
        margins.setLeft(m);
        margins.setRight(m);
    }

    if (m_options.contains("margins-left"))
        margins.setLeft(m_options["margins-left"].toDouble() / 100.0);
    if (m_options.contains("margins-right"))
        margins.setRight(m_options["margins-right"].toDouble() / 100.0);
    if (m_options.contains("margins-top"))
        margins.setTop(m_options["margins-top"].toDouble() / 100.0);
    if (m_options.contains("margins-bottom"))
        margins.setBottom(m_options["margins-bottom"].toDouble() / 100.0);

    return margins;
}

page_layout::Alignment
CommandLine::applyAlignment(page_layout::Alignment alignment) const
{
    if (m_options.contains("alignment"))
    {
        alignment.setVertical(page_layout::Alignment::VCENTER);
        alignment.setHorizontal(page_layout::Alignment::HCENTER);
    }

    if (m_options.contains("alignment-vertical"))
    {
        QString a = m_options["alignment-vertical"].toLower();
        if (a == "top") alignment.setVertical(page_layout::Alignment::TOP);
        if (a == "center") alignment.setVertical(page_layout::Alignment::VCENTER);
        if (a == "bottom") alignment.setVertical(page_layout::Alignment::BOTTOM);
    }

    if (m_options.contains("alignment-horizontal"))
    {
        QString a = m_options["alignment-horizontal"].toLower();
        if (a == "left") alignment.setHorizontal(page_layout::Alignment::LEFT);
        if (a == "center") alignment.setHorizontal(page_layout::Alignment::HCENTER);
        if (a == "right") alignment.setHorizontal(page_layout::Alignment::RIGHT);
    }

    return alignment;
}

Despeckle::Level
CommandLine::fetchContentDetection()
{
    Despeckle::Level level = Despeckle::NORMAL;

    if (m_options["content-detection"] != "")
    {
        QString cm = m_options["content-detection"].toLower();
        if (cm == "cautious")
            level = Despeckle::CAUTIOUS;
        else if (cm == "aggressive")
            level = Despeckle::AGGRESSIVE;
    }

    return level;
}


QRectF
CommandLine::fetchContentRect()
{
    QRegularExpressionMatch rx_match;

    if (!hasContentRect())
        return QRectF();

    QRegularExpression rx("([\\d\\.]+)x([\\d\\.]+):([\\d\\.]+)x([\\d\\.]+)");

    if ((rx_match = rx.match(m_options["content-box"])).hasMatch())
    {
        return QRectF(rx_match.captured(1).toFloat(), rx_match.captured(2).toFloat(), rx_match.captured(3).toFloat(), rx_match.captured(4).toFloat());
    }

    std::cout << "invalid --content-box=" << m_options["content-box"].toLocal8Bit().constData() << "\n";
    exit(1);
}


CommandLine::Orientation
CommandLine::fetchOrientation()
{
    if (!hasOrientation())
        return TOP;

    Orientation orient;
    QString cli_orient = m_options["orientation"];

    if (cli_orient == "left")
    {
        orient = LEFT;
    }
    else if (cli_orient == "right")
    {
        orient = RIGHT;
    }
    else if (cli_orient == "upsidedown")
    {
        orient = UPSIDEDOWN;
    }
    else
    {
        std::cout << "Wrong orientation " << m_options["orientation"].toLocal8Bit().constData() << "\n";
        exit(1);
    }

    return orient;
}


QString
CommandLine::fetchOutputProjectFile()
{
    if (!hasOutputProject())
        return QString();

    return m_options["output-project"];
}

int
CommandLine::fetchThreshold()
{
    if (!hasThreshold())
        return 0;

    return m_options["threshold"].toInt();
}

double
CommandLine::fetchDeskewAngle()
{
    if (!hasDeskewAngle())
        return 0.0;

    return m_options["rotate"].toDouble();
}

int
CommandLine::fetchStartFilterIdx()
{
    if (!hasStartFilterIdx())
        return 0;

    return m_options["start-filter"].toInt() - 1;
}

int
CommandLine::fetchEndFilterIdx()
{
    if (!hasEndFilterIdx())
        return 5;

    return m_options["end-filter"].toInt() - 1;
}

output::DespeckleLevel
CommandLine::fetchDespeckleLevel()
{
    if (!hasDespeckle())
        return output::DESPECKLE_NORMAL;

    output::DespeckleLevel const level = output::despeckleLevelFromString(m_options["despeckle"].toLower());
    // A custom level needs a factor, and the CLI has no option for it.
    if (level == output::DESPECKLE_CUSTOM)
    {
        // The GUI ignores a bad CLI value, as it did before.
        if (isGui())
            return output::DESPECKLE_NORMAL;
        std::cout << "Wrong despeckle " << m_options["despeckle"].toLocal8Bit().constData() << "\n";
        exit(1);
    }

    return level;
}

double
CommandLine::fetchScalingFactor()
{
    if (!hasScalingFactor())
        return output::Settings::defaultScalingFactor();

    bool ok = false;
    double const factor = m_options["scaling-factor"].toDouble(&ok);
    if (!ok || factor < output::Settings::minScalingFactor() || factor > output::Settings::maxScalingFactor())
    {
        if (isGui())
            return output::Settings::defaultScalingFactor();
        std::cout << "Wrong scaling factor " << m_options["scaling-factor"].toLocal8Bit().constData() << "\n";
        exit(1);
    }

    return factor;
}

deskew::DewarpingMode
CommandLine::fetchDewarpingMode()
{
    if (!hasDewarping())
        return deskew::DewarpingMode::OFF;

    QString const mode = m_options["dewarping"].toLower();
    // Manual dewarping needs curves from the GUI, so the CLI accepts only off and auto.
    if (mode != "off" && mode != "auto")
    {
        if (isGui())
            return deskew::DewarpingMode::OFF;
        std::cout << "Error: --dewarping must be off or auto." << "\n";
        exit(1);
    }

    return deskew::DewarpingMode(mode);
}

dewarping::DepthPerception
CommandLine::fetchDepthPerception()
{
    if (!hasDepthPerception())
        return dewarping::DepthPerception();

    bool ok = false;
    double const value = m_options["depth-perception"].toDouble(&ok);
    // DepthPerception clamps a bad value without a message, so the CLI checks the range first.
    if (!ok || value < dewarping::DepthPerception::minValue() || value > dewarping::DepthPerception::maxValue())
    {
        if (isGui())
            return dewarping::DepthPerception();
        std::cout << "Error: --depth-perception must be a number from 0.0 to 4.0." << "\n";
        exit(1);
    }

    return dewarping::DepthPerception(value);
}

double
CommandLine::fetchNormalizeIllumination()
{
    if (!hasNormalizeIllumination())
        return 1.0;

    QString const value = m_options["normalize-illumination"].toLower();
    // The bare switch stores "true", so it gives the full strength.
    if (value == "true")
        return 1.0;
    if (value == "false")
        return 0.0;

    bool ok = false;
    double const coef = value.toDouble(&ok);
    if (!ok || coef < 0.0 || coef > 1.0)
    {
        if (isGui())
            return 1.0;
        std::cout << "Error: --normalize-illumination must be true, false or a number from 0.0 to 1.0." << "\n";
        exit(1);
    }

    return coef;
}

bool
CommandLine::fetchGrayscaleFirst()
{
    if (!hasGrayscaleFirst())
        return false;

    QString const value = m_options["grayscale-first"].toLower();
    if (value == "true" || value == "1")
        return true;
    if (value == "false" || value == "0")
        return false;

    // A typo must not change the option without a message.
    if (isGui())
        return false;
    std::cout << "Error: --grayscale-first must be true, false, 1 or 0." << "\n";
    exit(1);
}
bool
CommandLine::hasMargins() const
{
    return(
              m_options.contains("margins") ||
              m_options.contains("margins-left") ||
              m_options.contains("margins-right") ||
              m_options.contains("margins-top") ||
              m_options.contains("margins-bottom")
          );
}

bool
CommandLine::hasAlignment() const
{
    return(
              m_options.contains("alignment") ||
              m_options.contains("alignment-vertical") ||
              m_options.contains("alignment-horizontal")
          );
}

