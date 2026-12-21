/*
    Scan Tailor - Interactive post-processing tool for scanned pages.

    ConsoleBatch - Batch processing scanned pages from command line.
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

#include <vector>
#include <iostream>
#include <set>
#include <string>
#include <assert.h>
#include <algorithm>
#include <atomic>
#include <exception>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <thread>


#include <QCoreApplication>
#include <QFile>
#include <QString>
#include <QIODevice>
#include <QDomDocument>
#include <QWidget>
#include <QtCore/QMap>
#include <QtCore/QFileInfo>
#include <QtCore/QDir>
#include <QThread>
#include <QtCore/QDebug>
#include <QtCore/QTextStream>
#include <QtCore/QStringList>
#include <QtCore/QSize>

#include "Utils.h"
#include "IntrusivePtr.h"
#include "NonCopyable.h"
#include "ProjectPages.h"
#include "PageSelectionAccessor.h"
#include "StageSequence.h"
#include "ProcessingTaskQueue.h"
#include "FileNameDisambiguator.h"
#include "OutputFileNameGenerator.h"
#include "ImageInfo.h"
#include "ImageFileInfo.h"
#include "PageInfo.h"
#include "PageSequence.h"
#include "ImageId.h"
#include "ThumbnailPixmapCache.h"
#include "LoadFileTask.h"
#include "ProjectWriter.h"
#include "ProjectReader.h"
#include "OrthogonalRotation.h"
#include "SelectedPage.h"
#include "acceleration/DefaultAccelerationProvider.h"

#include "stages/fix_orientation/Settings.h"
#include "stages/fix_orientation/Filter.h"
#include "stages/fix_orientation/Task.h"
#include "stages/fix_orientation/CacheDrivenTask.h"
#include "stages/page_split/Settings.h"
#include "stages/page_split/Filter.h"
#include "stages/page_split/Task.h"
#include "stages/page_split/CacheDrivenTask.h"
#include "stages/deskew/Settings.h"
#include "stages/deskew/Filter.h"
#include "stages/deskew/Task.h"
#include "stages/deskew/CacheDrivenTask.h"
#include "stages/select_content/Settings.h"
#include "stages/select_content/Filter.h"
#include "stages/select_content/Task.h"
#include "stages/select_content/CacheDrivenTask.h"
#include "stages/page_layout/Settings.h"
#include "stages/page_layout/Filter.h"
#include "stages/page_layout/Task.h"
#include "stages/page_layout/CacheDrivenTask.h"
#include "stages/output/Settings.h"
#include "stages/output/Params.h"
#include "stages/output/Filter.h"
#include "stages/output/Task.h"
#include "stages/output/CacheDrivenTask.h"



#include "ConsoleBatch.h"
#include "CommandLine.h"

ConsoleBatch::ConsoleBatch(std::vector<ImageFileInfo> const& images, QString const& output_directory, ::Qt::LayoutDirection const layout)
    :   batch(true), debug(true),
        m_pAccelerationProvider(nullptr),
        m_ptrDisambiguator(new FileNameDisambiguator()),
        m_ptrPages(new ProjectPages(images, ProjectPages::AUTO_PAGES, layout))
{
    try {
        m_pAccelerationProvider = new DefaultAccelerationProvider(::QCoreApplication::instance());
    } catch (...) {
        std::cerr << "Warning: Failed to initialize acceleration provider, continuing without acceleration." << std::endl;
    }
    
    PageSelectionAccessor const accessor((::IntrusivePtr<PageSelectionProvider>())); // Won't really be used anyway.
    m_ptrStages = ::IntrusivePtr<StageSequence>(new StageSequence(m_ptrPages, accessor));

    std::shared_ptr<AcceleratableOperations> accel_ops;
    if (m_pAccelerationProvider) {
        try {
            accel_ops = m_pAccelerationProvider->getOperations();
        } catch (...) {
            std::cerr << "Warning: Failed to get acceleration operations, using non-accelerated mode." << std::endl;
        }
    }
    m_ptrThumbnailCache = Utils::createThumbnailCache(output_directory, accel_ops);
    m_outFileNameGen = OutputFileNameGenerator(m_ptrDisambiguator, output_directory, m_ptrPages->layoutDirection());
}

// The GUI does the same at exit, because some OpenCL implementations fail when a plugin unloads after main() returns.
ConsoleBatch::~ConsoleBatch()
{
    if (m_pAccelerationProvider)
    {
        m_pAccelerationProvider->releaseResources();
    }
}

ConsoleBatch::ConsoleBatch(::QString const project_file)
    :   batch(true), debug(true),
        m_pAccelerationProvider(nullptr)
{
    ::QFile file(project_file);
    if (!file.open(::QIODevice::ReadOnly))
    {
        throw std::runtime_error("Unable to open the project file.");
    }

    ::QDomDocument doc;
    if (!doc.setContent(&file))
    {
        throw std::runtime_error("The project file is broken.");
    }

    file.close();

    m_ptrReader.reset(new ProjectReader(doc));
    m_ptrPages = m_ptrReader->pages();

    PageSelectionAccessor const accessor((::IntrusivePtr<PageSelectionProvider>())); // Won't be used anyway.
    m_ptrDisambiguator = m_ptrReader->namingDisambiguator();

    m_ptrStages = ::IntrusivePtr<StageSequence>(new StageSequence(m_ptrPages, accessor));
    m_ptrReader->readFilterSettings(m_ptrStages->filters());

    CommandLine const& cli = CommandLine::get();
    ::QString output_directory = m_ptrReader->outputDirectory();
    if (!cli.outputDirectory().isEmpty())
    {
        output_directory = cli.outputDirectory();
    }

    // The plugin loads only after the project reads without an error, because the destructor that releases it does not run after a throw.
    try {
        m_pAccelerationProvider = new DefaultAccelerationProvider(::QCoreApplication::instance());
    } catch (...) {
        std::cerr << "Warning: Failed to initialize acceleration provider, continuing without acceleration." << std::endl;
    }

    // Create thumbnail cache with null pointer check
    std::shared_ptr<AcceleratableOperations> accel_ops;
    if (m_pAccelerationProvider) {
        try {
            accel_ops = m_pAccelerationProvider->getOperations();
        } catch (...) {
            std::cerr << "Warning: Failed to get acceleration operations, using non-accelerated mode." << std::endl;
        }
    }
    m_ptrThumbnailCache = Utils::createThumbnailCache(output_directory, accel_ops);
    m_outFileNameGen = OutputFileNameGenerator(m_ptrDisambiguator, output_directory, m_ptrPages->layoutDirection());
}


IntrusivePtr<LoadFileTask>
ConsoleBatch::createCompositeTask(
    PageInfo const& page,
    int const last_filter_idx)
{
    ::IntrusivePtr<fix_orientation::Task> fix_orientation_task;
    ::IntrusivePtr<page_split::Task> page_split_task;
    IntrusivePtr<deskew::Task> deskew_task;
    IntrusivePtr<select_content::Task> select_content_task;
    IntrusivePtr<page_layout::Task> page_layout_task;
    IntrusivePtr<output::Task> output_task;

    if (batch)
    {
        debug = false;
    }
    if (last_filter_idx >= m_ptrStages->outputFilterIdx())
    {
        output_task = m_ptrStages->outputFilter()->createTask(
                          page.id(), m_ptrThumbnailCache, m_outFileNameGen, batch, debug
                      );
        debug = false;
    }
    if (last_filter_idx >= m_ptrStages->pageLayoutFilterIdx())
    {
        page_layout_task = m_ptrStages->pageLayoutFilter()->createTask(
                               page.id(), output_task, batch, debug
                           );
        debug = false;
    }
    if (last_filter_idx >= m_ptrStages->selectContentFilterIdx())
    {
        select_content_task = m_ptrStages->selectContentFilter()->createTask(
                                  page.id(), page_layout_task, batch, debug
                              );
        debug = false;
    }
    if (last_filter_idx >= m_ptrStages->deskewFilterIdx())
    {
        deskew_task = m_ptrStages->deskewFilter()->createTask(
                          page.id(), select_content_task, batch, debug
                      );
        debug = false;
    }
    if (last_filter_idx >= m_ptrStages->pageSplitFilterIdx())
    {
        page_split_task = m_ptrStages->pageSplitFilter()->createTask(
                              page, deskew_task, batch, debug
                          );
        debug = false;
    }
    if (last_filter_idx >= m_ptrStages->fixOrientationFilterIdx())
    {
        fix_orientation_task = m_ptrStages->fixOrientationFilter()->createTask(
                                   page.id(), page_split_task, batch
                               );
        debug = false;
    }
    assert(fix_orientation_task);

    std::shared_ptr<AcceleratableOperations> accel_ops;
    if (m_pAccelerationProvider) {
        try {
            accel_ops = m_pAccelerationProvider->getOperations();
        } catch (...) {
            std::cerr << "Warning: Failed to get acceleration operations, using non-accelerated mode." << std::endl;
        }
    }
    
    return IntrusivePtr<LoadFileTask>(
               new LoadFileTask(
                   BackgroundTask::BATCH, page,
                   accel_ops,
                   m_ptrThumbnailCache, m_ptrPages, fix_orientation_task
               )
           );
}


void
ConsoleBatch::checkImageFiles() const
{
    std::set<QString> checked;
    int bad_files = 0;
    PageSequence const images = m_ptrPages->toPageSequence(IMAGE_VIEW);
    for (unsigned i = 0; i < images.numPages(); i++)
    {
        QString const path = images.pageAt(i).imageId().filePath();
        if (!checked.insert(path).second)
        {
            continue;
        }
        QFileInfo const file(path);
        QString const native_path = QDir::toNativeSeparators(file.absoluteFilePath());
        if (!file.exists())
        {
            std::cerr << "Error: The image file does not exist: " << native_path.toLocal8Bit().constData() << std::endl;
            ++bad_files;
        }
        else if (!file.isFile() || !file.isReadable())
        {
            std::cerr << "Error: The image file cannot be read: " << native_path.toLocal8Bit().constData() << std::endl;
            ++bad_files;
        }
    }

    if (bad_files > 0)
    {
        throw std::runtime_error(
            "Error: " + std::to_string(bad_files) + " image file(s) are missing or cannot be read. No page was processed."
        );
    }
}


// process the image vector **images** and save output to **output_dir**
// The first exception stops the start of new pages, and the other workers finish their current pages before it goes on.
static void
runPages(int const count, int const threads, std::function<void(int)> const& process_page)
{
    if (threads <= 1 || count <= 1)
    {
        for (int i = 0; i < count; ++i)
        {
            process_page(i);
        }
        return;
    }

    std::atomic<int> next(0);
    std::atomic<bool> stop(false);
    std::exception_ptr error;
    std::mutex error_mutex;
    std::vector<std::thread> workers;
    auto const join_all = [&]()
    {
        for (std::thread& worker : workers)
        {
            worker.join();
        }
    };
    try
    {
        for (int t = 0; t < std::min(threads, count); ++t)
        {
            workers.emplace_back([&]()
            {
                for (int i = next++; i < count && !stop; i = next++)
                {
                    try
                    {
                        process_page(i);
                    }
                    catch (...)
                    {
                        std::lock_guard<std::mutex> const lock(error_mutex);
                        if (!error)
                        {
                            error = std::current_exception();
                        }
                        stop = true;
                    }
                }
            });
        }
    }
    catch (...)
    {
        // Without the join, the destructor of a running std::thread stops the program.
        stop = true;
        join_all();
        throw;
    }
    join_all();
    if (error)
    {
        std::rethrow_exception(error);
    }
}

static int
threadCount(CommandLine const& cli)
{
    if (!cli.hasThreads())
    {
        return 1;
    }
    // As in the GUI, the limit is the number of processor cores, and one thread on 32-bit builds, because the pages need much memory.
    int const max_threads = sizeof(void*) > 4 ? std::max(1, QThread::idealThreadCount()) : 1;
    QString const value = cli.threads();
    if (value == QLatin1String("auto"))
    {
        return max_threads;
    }
    bool ok = false;
    int const threads = value.toInt(&ok);
    if (!ok || threads < 1)
    {
        throw std::runtime_error("Error: --threads needs a number of 1 or more, or auto, as in --threads=4.");
    }
    return std::min(threads, max_threads);
}

void
ConsoleBatch::process()
{
    CommandLine const& cli = CommandLine::get();

    // A missing file gives only an error result without a message, so check all files before the first stage.
    checkImageFiles();

    int startFilterIdx = m_ptrStages->fixOrientationFilterIdx();
    if (cli.hasStartFilterIdx())
    {
        unsigned int sf = cli.getStartFilterIdx();
        if (sf>=m_ptrStages->filters().size())
            throw std::runtime_error("Start filter out of range");
        startFilterIdx = sf;
    }

    int endFilterIdx = m_ptrStages->outputFilterIdx();
    if (cli.hasEndFilterIdx())
    {
        unsigned int ef = cli.getEndFilterIdx();
        if (ef>=m_ptrStages->filters().size())
            throw std::runtime_error("End filter out of range");
        endFilterIdx = ef;
    }

    int const threads = threadCount(cli);

    for (int j=startFilterIdx; j<=endFilterIdx; j++)
    {
        if (cli.isVerbose())
            std::cout << "Filter: " << (j+1) << "\n";

        PageSequence page_sequence = m_ptrPages->toPageSequence(PAGE_VIEW);
        setupFilter(j, page_sequence.selectAll());
        std::mutex mutex;
        int failed_pages = 0;
        runPages(int(page_sequence.numPages()), threads, [&](int const i)
        {
            PageInfo const page = page_sequence.pageAt(i);
            IntrusivePtr<LoadFileTask> bgTask;
            {
                // createCompositeTask() changes the debug member, and the output lines must not mix.
                std::lock_guard<std::mutex> const lock(mutex);
                if (cli.isVerbose())
                    std::cout << "\tProcessing: " << page.imageId().filePath().toLocal8Bit().constData() << "\n";
                bgTask = createCompositeTask(page, j);
            }
            (*bgTask)();
            if (bgTask->loadFailed())
            {
                std::lock_guard<std::mutex> const lock(mutex);
                std::cerr << "Error: The image cannot be loaded: "
                          << QDir::toNativeSeparators(QFileInfo(page.imageId().filePath()).absoluteFilePath()).toLocal8Bit().constData();
                if (page.imageId().isMultiPageFile())
                {
                    std::cerr << " (page " << page.imageId().page() << ")";
                }
                std::cerr << std::endl;
                ++failed_pages;
            }
        });
        if (failed_pages > 0)
        {
            throw std::runtime_error(
                "Error: " + std::to_string(failed_pages) + " page(s) failed because their images cannot be loaded."
            );
        }
    }
}

void
ConsoleBatch::saveProject(QString const project_file)
{
    PageInfo fpage = m_ptrPages->toPageSequence(PAGE_VIEW).pageAt(0);
    SelectedPage sPage(fpage.id(), IMAGE_VIEW);
    ProjectWriter writer(m_ptrPages, sPage, m_outFileNameGen);
    writer.write(project_file, m_ptrStages->filters());
}


void
ConsoleBatch::setupFilter(int idx, std::set<PageId> allPages)
{
    if (idx == m_ptrStages->fixOrientationFilterIdx())
        setupFixOrientation(allPages);
    else if (idx == m_ptrStages->pageSplitFilterIdx())
        setupPageSplit(allPages);
    else if (idx == m_ptrStages->deskewFilterIdx())
        setupDeskew(allPages);
    else if (idx == m_ptrStages->selectContentFilterIdx())
        setupSelectContent(allPages);
    else if (idx == m_ptrStages->pageLayoutFilterIdx())
        setupPageLayout(allPages);
    else if (idx == m_ptrStages->outputFilterIdx())
        setupOutput(allPages);
}


void
ConsoleBatch::setupFixOrientation(std::set<PageId> allPages)
{
    IntrusivePtr<fix_orientation::Filter> fix_orientation = m_ptrStages->fixOrientationFilter();
    CommandLine const& cli = CommandLine::get();

    for (std::set<PageId>::iterator i=allPages.begin(); i!=allPages.end(); i++)
    {
        PageId page = *i;

        OrthogonalRotation rotation;
        // FIX ORIENTATION FILTER
        if (cli.hasOrientation())
        {
            switch(cli.getOrientation())
            {
            case CommandLine::LEFT:
                rotation.prevClockwiseDirection();
                break;
            case CommandLine::RIGHT:
                rotation.nextClockwiseDirection();
                break;
            case CommandLine::UPSIDEDOWN:
                rotation.nextClockwiseDirection();
                rotation.nextClockwiseDirection();
                break;
            default:
                break;
            }
            fix_orientation->getSettings()->applyRotation(page.imageId(), rotation);
        }
    }
}


void
ConsoleBatch::setupPageSplit(std::set<PageId> allPages)
{
    Q_UNUSED(allPages);
    
    IntrusivePtr<page_split::Filter> page_split = m_ptrStages->pageSplitFilter();
    CommandLine const& cli = CommandLine::get();

    // PAGE SPLIT
    if (cli.hasLayout())
    {
        page_split->getSettings()->setLayoutTypeForAllPages(cli.getLayout());
    }
}


void
ConsoleBatch::setupDeskew(std::set<PageId> allPages)
{
    IntrusivePtr<deskew::Filter> deskew = m_ptrStages->deskewFilter();
    CommandLine const& cli = CommandLine::get();

    for (std::set<PageId>::iterator i=allPages.begin(); i!=allPages.end(); i++)
    {
        PageId page = *i;

        // DESKEW FILTER
        OrthogonalRotation rotation;
        if (cli.hasDeskewAngle() || cli.hasDeskew())
        {
            double angle = 0.0;
            if (cli.hasDeskewAngle())
                angle = cli.getDeskewAngle();
            deskew::Dependencies deps(QPolygonF()/*XXX*/, rotation);
            deskew::Params params(deps);
            params.setDistortionType(deskew::DistortionType::ROTATION);
            params.getParamsRotation().setCompensationAngleDeg(angle);
            deskew->getSettings()->setPageParams(page, params);
        }
    }
}


void
ConsoleBatch::setupSelectContent(std::set<PageId> allPages)
{
    IntrusivePtr<select_content::Filter> select_content = m_ptrStages->selectContentFilter();
    CommandLine const& cli = CommandLine::get();

    for (std::set<PageId>::iterator i=allPages.begin(); i!=allPages.end(); i++)
    {
        PageId page = *i;

        // SELECT CONTENT FILTER
        if (cli.hasContentRect())
        {
#if 0
            QRectF rect(cli.getContentRect());
            QSizeF size_mm(rect.width(), rect.height());
            select_content::Dependencies deps;
            select_content::Params params(rect, size_mm, deps, MODE_MANUAL);
            select_content->getSettings()->setPageParams(page, params);
#endif
        }
    }
}

void
ConsoleBatch::setupPageLayout(std::set<PageId> allPages)
{
    IntrusivePtr<page_layout::Filter> page_layout = m_ptrStages->pageLayoutFilter();
    CommandLine const& cli = CommandLine::get();

    for (std::set<PageId>::iterator i=allPages.begin(); i!=allPages.end(); i++)
    {
        PageId page = *i;

        // PAGE LAYOUT FILTER
        if (cli.hasMargins())
            page_layout->getSettings()->setHardMargins(page, cli.applyMargins(page_layout->getSettings()->getHardMargins(page)));
        if (cli.hasAlignment())
            page_layout->getSettings()->setPageAlignment(page, cli.applyAlignment(page_layout->getSettings()->getPageAlignment(page)));
    }
}


void
ConsoleBatch::setupOutput(std::set<PageId> allPages)
{
    IntrusivePtr<output::Filter> output = m_ptrStages->outputFilter();
    CommandLine const& cli = CommandLine::get();

    // The scaling factor is one value for all pages, as in the GUI.
    if (cli.hasScalingFactor())
        output->getSettings()->setScalingFactor(cli.getScalingFactor());

    for (std::set<PageId>::iterator i=allPages.begin(); i!=allPages.end(); i++)
    {
        PageId page = *i;

        // OUTPUT FILTER
        output::Params params(output->getSettings()->getParams(page));

        output::ColorParams colorParams = params.colorParams();
        if (cli.hasColorMode())
            colorParams.setColorMode(cli.getColorMode());

        if (cli.hasWhiteMargins())
        {
            output::ColorGrayscaleOptions cgo(colorParams.colorGrayscaleOptions());
            cgo.setWhiteMargins(true);
            colorParams.setColorGrayscaleOptions(cgo);
        }

        if (cli.hasThreshold())
        {
            output::BlackWhiteOptions bwo(colorParams.blackWhiteOptions());
            bwo.setThresholdAdjustment(cli.getThreshold());
            colorParams.setBlackWhiteOptions(bwo);
        }

        params.setColorParams(colorParams);

        if (cli.hasDespeckle())
        {
            // The output uses the factor, so it must agree with the level, as in the GUI.
            params.setDespeckleLevel(cli.getDespeckleLevel());
            params.setDespeckleFactor(output::despeckleLevelToFactor(cli.getDespeckleLevel()));
        }

        output->getSettings()->setParams(page, params);
    }
}
