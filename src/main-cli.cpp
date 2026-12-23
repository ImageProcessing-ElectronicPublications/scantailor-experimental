/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
    Copyright (C) 2007-2009  Joseph Artsimovich <joseph_a@mail.ru>
    Copyright (C) 2011  Petr Kovar <pejuko@gmail.com>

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

#include <QCoreApplication>
#include <QDir>
#include <QString>
#include <QStringList>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QImageReader>
#endif
#include <algorithm>
#include <iostream>
#include <QFileInfo>
#include <QJsonObject>
#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "config.h"
#include "foundation/MultipleTargetsSupport.h"
#include "CommandLine.h"
#include "ConsoleBatch.h"
#include "imageproc/BlockCache.h"

static void
printRunError(QString const& message)
{
    QJsonObject ev;
    ev["event"] = QStringLiteral("run_end");
    ev["status"] = QStringLiteral("error");
    ev["error"] = message;
    ConsoleBatch::printJsonLine(ev);
}


int main(int argc, char **argv)
{
#ifdef __GLIBC__
    // Big image buffers stay in one heap arena, thus each page uses the memory again and the page faults stop.
    mallopt(M_ARENA_MAX, 1);
    mallopt(M_MMAP_THRESHOLD, 1 << 30);
    mallopt(M_TRIM_THRESHOLD, 1 << 30);
#endif
#ifdef _WIN32
    // Windows gives each big block back to the system, and a new block costs a page fault for each 4 KB.
    imageproc::block_cache::enable(size_t(192) << 20);
#endif
    QCoreApplication app(argc, argv);

    // The CLI reads the GUI settings, such as OpenCL, and on Windows QSettings reads nothing without an organization name.
    app.setApplicationName("Scan Tailor Experimental");
    app.setOrganizationName("Scan Tailor");
    app.setOrganizationDomain("scantailor.sourceforge.net");

#ifdef _WIN32
    // Get rid of all references to Qt's installation directory.
    app.setLibraryPaths(QStringList(app.applicationDirPath()));
#endif

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QImageReader::setAllocationLimit(0);
#endif

    // An installed CLI finds the OpenCL plugin only in these folders, as the GUI does.
    QStringList const plugin_dirs(QString::fromUtf8(PLUGIN_DIRS).split(QChar(':'), QStringSkipEmptyParts));
    for (int i = plugin_dirs.size() - 1; i >= 0; --i)
    {
        QString const& path = plugin_dirs[i];
        app.addLibraryPath(QDir::isAbsolutePath(path) ? path : app.applicationDirPath() + QChar('/') + path);
    }

    // The parser can write text, thus send that text to stderr before parsing when stdout must carry only JSON lines.
    QStringList const args(app.arguments());
    bool const json = std::any_of(args.begin(), args.end(), [](QString const& arg)
    {
        return arg == QLatin1String("--json-progress") || arg.startsWith(QLatin1String("--json-progress="));
    });
    if (json)
    {
        std::cout.rdbuf(std::cerr.rdbuf());
    }

    // parse command line arguments
    CommandLine cli(app.arguments(), false);
    CommandLine::set(cli);

    if (cli.isError())
    {
        cli.printHelp();
        if (json)
        {
            printRunError(QStringLiteral("invalid command line"));
        }
        return 1;
    }

    // A project has its own output directory, so only a run on images needs one on the command line.
    bool const no_output = cli.outputDirectory().isEmpty() && cli.projectFile().isEmpty();
    if (cli.hasHelp() || no_output || (cli.images().size()==0 && cli.projectFile().isEmpty()))
    {
        cli.printHelp();
        // A script that reads the JSON lines must see a failed run in the exit code too.
        if (json && !cli.hasHelp())
        {
            printRunError(QStringLiteral("no input images or no output directory"));
            return 1;
        }
        return 0;
    }

    // The parser gives "true" for an option without a value, and that is not a directory.
    if (cli.renderPreviewGiven()
            && (!cli.hasRenderPreview() || cli.getRenderPreviewDirectory() == "true"))
    {
        std::cerr << "Error: Use --render-preview=<directory>." << std::endl;
        if (json)
        {
            printRunError(QStringLiteral("invalid --render-preview value"));
        }
        return 1;
    }
    if (cli.hasRenderPreviewSize() && cli.getRenderPreviewSize() <= 0)
    {
        std::cerr << "Error: Use --render-preview-size=<pixels> with a positive number." << std::endl;
        if (json)
        {
            printRunError(QStringLiteral("invalid --render-preview-size value"));
        }
        return 1;
    }

    // The check comes before the processing, so that a missing file name does not lose the result of a long run.
    if (cli.isProjectSaveRequested() && !cli.hasOutputProject())
    {
        std::cerr << "Error: No project file to save to: give a name, or use a project as the input." << std::endl;
        if (json)
        {
            printRunError(QStringLiteral("no project file to save to"));
        }
        return 1;
    }

    // The parser only reads the options, so the CLI makes the directory of --output-dir here.
    if (!cli.outputDirectory().isEmpty() && !QDir().mkpath(cli.outputDirectory()))
    {
        std::cerr << "Error: Cannot make the output directory: " << cli.outputDirectory().toLocal8Bit().constData() << std::endl;
        if (json)
        {
            printRunError(QStringLiteral("cannot make the output directory"));
        }
        return 1;
    }

    std::unique_ptr<ConsoleBatch> cbatch;
    QString load_error;

    try
    {
        if (!cli.projectFile().isEmpty())
        {
            cbatch.reset(new ConsoleBatch(cli.projectFile()));
        }
        else
        {
            cbatch.reset(new ConsoleBatch(cli.images(), cli.outputDirectory(), cli.getLayoutDirection()));
        }
        cbatch->process();
    }
    catch (PageLoadError const& e)
    {
        // The good pages have their results, so the previews and the project save still run.
        std::cerr << e.what() << std::endl;
        load_error = QString::fromLocal8Bit(e.what());
    }
    catch(std::exception const& e)
    {
        std::cerr << e.what() << std::endl;
        if (json)
        {
            printRunError(QString::fromLocal8Bit(e.what()));
        }
        // A return, not exit(), so that the destructor of ConsoleBatch releases the OpenCL resources.
        return 1;
    }

    // Previews come before the save, so that the saved project holds what they read, but a preview error does not stop the save.
    bool preview_failed = false;
    if (cli.hasRenderPreview())
    {
        try
        {
            preview_failed = cbatch->renderPreviews(cli.getRenderPreviewDirectory(), cli.getRenderPreviewSize()) > 0;
        }
        catch (std::exception const& e)
        {
            std::cerr << e.what() << std::endl;
            preview_failed = true;
        }
    }

    if (cli.hasOutputProject() && !cbatch->saveProject(cli.outputProjectFile()))
    {
        if (json)
        {
            printRunError(QStringLiteral("cannot write the project file"));
        }
        return 1;
    }

    if (json)
    {
        if (!load_error.isEmpty())
        {
            printRunError(load_error);
        }
        else if (preview_failed)
        {
            printRunError(QStringLiteral("cannot write all previews"));
        }
        else
        {
            QJsonObject ev;
            ev["event"] = QStringLiteral("run_end");
            ev["status"] = QStringLiteral("ok");
            ev["pages"] = cbatch->pageCount();
            ev["page_errors"] = cbatch->pageErrorCount();
            if (cli.hasOutputProject())
            {
                ev["project"] = QFileInfo(cli.outputProjectFile()).absoluteFilePath();
            }
            ConsoleBatch::printJsonLine(ev);
        }
    }

    return (preview_failed || !load_error.isEmpty()) ? 1 : 0;
}
