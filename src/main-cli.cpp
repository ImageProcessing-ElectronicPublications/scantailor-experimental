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
#include <iostream>

#include "config.h"
#include "foundation/MultipleTargetsSupport.h"
#include "CommandLine.h"
#include "ConsoleBatch.h"


int main(int argc, char **argv)
{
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

    // parse command line arguments
    CommandLine cli(app.arguments(), false);
    CommandLine::set(cli);

    if (cli.hasHelp() || cli.outputDirectory().isEmpty() || (cli.images().size()==0 && cli.projectFile().isEmpty()))
    {
        cli.printHelp();
        return 0;
    }

    std::unique_ptr<ConsoleBatch> cbatch;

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
    catch(std::exception const& e)
    {
        std::cerr << e.what() << std::endl;
        // A return, not exit(), so that the destructor of ConsoleBatch releases the OpenCL resources.
        return 1;
    }

    if (cli.hasOutputProject())
        cbatch->saveProject(cli.outputProjectFile());
}
