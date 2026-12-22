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
#include <system_error>
#include <cstdint>
#include <memory>
#include <thread>
#include <cmath>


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
#include <QSettings>
#include <QtCore/QDebug>
#include <QtCore/QTextStream>
#include <QtCore/QStringList>
#include <QtCore/QSize>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <cstdio>

#include "Utils.h"
#include "FreeMemory.h"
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
#include "foundation/MultipleTargetsSupport.h"
#include "ContentBox.h"
#include "ImageLoader.h"
#include "filter_dc/ContentBoxCollector.h"
#include "imageproc/AbstractImageTransform.h"
#include "imageproc/AffineImageTransform.h"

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
#include "stages/page_layout/MatchSizeMode.h"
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

namespace
{

// The preview needs the transform of filters 1-3 and the content box, as the thumbnails of filter 4 get them.
class PreviewCollector : public ContentBoxCollector
{
public:
    PreviewCollector() : m_collected(false) {}

    virtual void process(imageproc::AbstractImageTransform const& xform, ContentBox const& content_box)
    {
        m_ptrXform = xform.clone();
        m_contentBox = content_box;
        m_collected = true;
    }

    bool collected() const
    {
        return m_collected;
    }

    imageproc::AbstractImageTransform const& xform() const
    {
        return *m_ptrXform;
    }

    ContentBox const& contentBox() const
    {
        return m_contentBox;
    }
private:
    std::unique_ptr<imageproc::AbstractImageTransform> m_ptrXform;
    ContentBox m_contentBox;
    bool m_collected;
};

// The cache tasks of the GUI give the transform of filters 1-3 and the content box without a new run of the filters.
bool
collectContentBox(StageSequence& stages, PageInfo const& page, PreviewCollector& collector)
{
    // The load of each page keeps the stored image size current, and the filters made their transforms from that size.
    QSize const size(page.metadata().size());
    if (size.isEmpty())
    {
        return false;
    }
    IntrusivePtr<fix_orientation::CacheDrivenTask> const task(
        stages.fixOrientationFilter()->createCacheDrivenTask(
            stages.pageSplitFilter()->createCacheDrivenTask(
                stages.deskewFilter()->createCacheDrivenTask(
                    stages.selectContentFilter()->createCacheDrivenTask(
                        IntrusivePtr<page_layout::CacheDrivenTask>()
                    )
                )
            )
        )
    );
    task->process(page, imageproc::AffineImageTransform(size), &collector);
    return collector.collected();
}

QImage
renderPreview(
    QImage const& image, imageproc::AbstractImageTransform const& full_xform,
    ContentBox const& content_box, int const max_size,
    std::shared_ptr<AcceleratableOperations> const& accel_ops)
{
    std::unique_ptr<imageproc::AbstractImageTransform> xform(full_xform.clone());
    QRectF const full_rect(xform->transformedCropArea().boundingRect());
    double const long_side = std::max(full_rect.width(), full_rect.height());
    double const scale = long_side > max_size ? max_size / long_side : 1.0;
    QTransform const full_to_preview(xform->scale(scale, scale));

    QPolygonF const crop_area(xform->transformedCropArea());
    QRect const target_rect(crop_area.boundingRect().toRect());
    // The transform of a dewarped page is not affine, so only materialize() gives the image of filters 1-3 for each type.
    QImage const page_image(
        xform->materialize(image, target_rect, QColor(0xef, 0xef, 0xef), accel_ops)
    );

    QImage preview(std::max(1, target_rect.width()), std::max(1, target_rect.height()), QImage::Format_RGB32);
    preview.fill(QColor(0xef, 0xef, 0xef));

    QPainter painter(&preview);
    painter.translate(-target_rect.topLeft());
    // A split page shares its outer rectangle with parts of the other page, so show only its crop area.
    QPainterPath clip_path;
    clip_path.addPolygon(crop_area);
    painter.setClipPath(clip_path);
    painter.drawImage(target_rect.topLeft(), page_image);
    painter.setClipping(false);

    // The same colors as the content box in the select_content view of the GUI.
    if (content_box.isValid())
    {
        QRectF const content_rect(full_to_preview.mapRect(content_box.toTransformedRect(full_xform)));
        QPen pen(QColor(0x00, 0x00, 0xff));
        pen.setWidth(1);
        pen.setCosmetic(true);
        painter.setPen(pen);
        painter.setBrush(QColor(0x00, 0x00, 0xff, 50));
        painter.drawRect(content_rect);
    }
    painter.end();

    return preview;
}

QJsonObject
rectToJson(QRectF const& rect)
{
    QJsonObject obj;
    obj["x"] = rect.x();
    obj["y"] = rect.y();
    obj["width"] = rect.width();
    obj["height"] = rect.height();
    return obj;
}

QJsonObject
lineToJson(QLineF const& line)
{
    QJsonObject obj;
    obj["x1"] = line.x1();
    obj["y1"] = line.y1();
    obj["x2"] = line.x2();
    obj["y2"] = line.y2();
    return obj;
}

QString
modeToString(AutoManualMode mode)
{
    return mode == MODE_MANUAL ? QStringLiteral("manual") : QStringLiteral("auto");
}

} // namespace

ConsoleBatch::ConsoleBatch(std::vector<ImageFileInfo> const& images, QString const& output_directory, ::Qt::LayoutDirection const layout)
    :   batch(true), debug(true), m_pageErrors(0),
        m_pAccelerationProvider(nullptr),
        m_ptrDisambiguator(new FileNameDisambiguator()),
        m_ptrPages(new ProjectPages(images, ProjectPages::AUTO_PAGES, layout)),
        m_hasPageFilter(false)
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
    :   batch(true), debug(true), m_pageErrors(0),
        m_pAccelerationProvider(nullptr),
        m_hasPageFilter(false)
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

    // The paths in the project are relative to the folder of the project file, as in the GUI.
    m_ptrReader.reset(new ProjectReader(doc, project_file));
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
    else if (!QDir(output_directory).exists())
    {
        // When somebody removes the output folder, the CLI makes it again, but not for a path from another computer.
        bool foreign_path = output_directory.isEmpty() || !QFileInfo(output_directory).absoluteDir().exists();
#ifndef _WIN32
        foreign_path = foreign_path || output_directory.contains(QChar('\\'));
#endif
        if (foreign_path || !QDir().mkpath(output_directory))
        {
            throw std::runtime_error(
                "Error: The output directory of the project does not exist: " + output_directory.toStdString()
                + ". Give one as the last argument or with --output-dir."
            );
        }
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
    // The run does not read the images of pages outside --pages, so they can be missing.
    std::set<ImageId> selected_images;
    if (m_hasPageFilter)
    {
        for (PageId const& id : selectedPages(m_ptrPages->toPageSequence(PAGE_VIEW)))
        {
            selected_images.insert(id.imageId());
        }
    }
    PageSequence const images = m_ptrPages->toPageSequence(IMAGE_VIEW);
    for (unsigned i = 0; i < images.numPages(); i++)
    {
        QString const path = images.pageAt(i).imageId().filePath();
        if (m_hasPageFilter && selected_images.count(images.pageAt(i).imageId()) == 0)
        {
            continue;
        }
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
    catch (std::system_error const&)
    {
        // If the system refuses more threads, the workers that started do all the pages, or this thread does them.
        if (workers.empty())
        {
            for (int i = 0; i < count; ++i)
            {
                process_page(i);
            }
            return;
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

static uint64_t const MIN_MEMORY_PER_PAGE = uint64_t(1) << 30;

static int
autoThreadCount(
    ProjectPages const& pages, bool const only_loads_images,
    double const scaling_factor, uint64_t const free_memory, int const max_threads)
{
    // Some filters use about 13 bytes for each pixel of the scan, and the output adds two 32-bit images.
    double const memory_per_pixel = 16.0 + 8.0 * scaling_factor * scaling_factor;
    uint64_t memory_per_page = MIN_MEMORY_PER_PAGE;
    PageSequence const sequence(pages.toPageSequence(IMAGE_VIEW));
    for (size_t i = 0; i < sequence.numPages(); ++i)
    {
        // The page size of the project is the size of the largest page, so one large scan makes all pages large.
        QSize const size(sequence.pageAt(i).metadata().size());
        if (size.isEmpty())
        {
            if (only_loads_images)
            {
                continue;
            }
            // A run that starts at a later filter does not know the memory for this page.
            return 1;
        }
        memory_per_page = std::max(memory_per_page, static_cast<uint64_t>(memory_per_pixel * size.width() * size.height()));
    }
    return static_cast<int>(std::max<uint64_t>(1, std::min<uint64_t>(free_memory / memory_per_page, max_threads)));
}

// Images with the same name in different folders share one output file, and two threads must not write it at the same time.
static bool
hasSharedOutputFiles(ProjectPages const& pages, OutputFileNameGenerator const& file_names)
{
    std::set<QString> names;
    PageSequence const sequence(pages.toPageSequence(PAGE_VIEW));
    for (size_t i = 0; i < sequence.numPages(); ++i)
    {
        // Some file systems do not see a difference between upper and lower case.
        if (!names.insert(file_names.fileNameFor(sequence.pageAt(i).id()).toLower()).second)
        {
            return true;
        }
    }
    return false;
}

static int
threadCount(
    CommandLine const& cli, ProjectPages const& pages, OutputFileNameGenerator const& file_names,
    bool const only_loads_images, double const scaling_factor, uint64_t const free_memory)
{
    if (!cli.hasThreads() && QSettings().value("settings/enable_opencl", false).toBool())
    {
        // All pages share one graphics card, and its memory can be too small for more than one page.
        return 1;
    }
    // As in the GUI, the limit is the number of processor cores, and one thread on 32-bit builds, because the pages need much memory.
    int const max_threads = sizeof(void*) > 4 ? std::max(1, QThread::idealThreadCount()) : 1;
    QString const value = cli.threads();
    if (!cli.hasThreads() || value == QLatin1String("auto"))
    {
        return hasSharedOutputFiles(pages, file_names) ? 1 : autoThreadCount(pages, only_loads_images, scaling_factor, free_memory, max_threads);
    }
    bool ok = false;
    int const threads = value.toInt(&ok);
    if (!ok || threads < 1)
    {
        throw std::runtime_error("Error: --threads needs a number of 1 or more, or auto, as in --threads=4.");
    }
    return hasSharedOutputFiles(pages, file_names) ? 1 : std::min(threads, max_threads);
}

void
ConsoleBatch::process()
{
    CommandLine const& cli = CommandLine::get();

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

    int const split_idx = m_ptrStages->pageSplitFilterIdx();
    bool const split_in_run = startFilterIdx <= split_idx && endFilterIdx >= split_idx;

    // Read --pages before the file check, because only the images of the selected pages must exist.
    if (cli.hasPages())
    {
        parsePageFilter(cli.pages(), split_in_run);
    }

    // A missing file gives only an error result without a message, so check all files before the first stage.
    checkImageFiles();

    // Filter 2 can move the split line of both halves, so the other half also needs the later filters.
    if (m_hasPageFilter && split_in_run)
    {
        for (PageId const& id : m_filterPages)
        {
            m_filterImages.insert(id.imageId());
        }
        m_filterPages.clear();
    }

    if (endFilterIdx >= m_ptrStages->outputFilterIdx())
    {
        // The output task writes the automask only when the cache directory exists, and the GUI makes it at project load.
        Utils::maybeCreateCacheDir(m_outFileNameGen.outDir());
    }

    bool const json = cli.isJsonProgress();
    // The buffers of the first pages stay in the process, so a later value would be too small.
    uint64_t const free_memory = freeMemoryBytes();

    for (int j=startFilterIdx; j<=endFilterIdx; j++)
    {
        if (cli.isVerbose())
            std::cout << "Filter: " << (j+1) << "\n";

        // Pages outside --pages still count in the aggregate size, as in a GUI batch from the current page.
        bool const check_agg_size = m_hasPageFilter && j == m_ptrStages->pageLayoutFilterIdx();
        // At the output stage, a page with old page layout settings can change the aggregate size, and other pages then keep the old size.
        bool const check_output_agg_size = j == m_ptrStages->outputFilterIdx();
        QSizeF const agg_size_before = (check_agg_size || check_output_agg_size)
                                       ? m_ptrStages->pageLayoutFilter()->getSettings()->getAggregateHardSize()
                                       : QSizeF();

        PageSequence page_sequence = m_ptrPages->toPageSequence(PAGE_VIEW);
        std::set<PageId> const selection = selectedPages(page_sequence);
        setupFilter(j, selection);

        // The image sizes are known after the first load, and the scaling factor after the setup of the output filter.
        int const threads = threadCount(
            cli, *m_ptrPages, m_outFileNameGen,
            j == m_ptrStages->fixOrientationFilterIdx(),
            m_ptrStages->outputFilter()->getSettings()->scalingFactor(), free_memory
        );

        // The JSON index is the page index in the project, so that it has the same meaning with and without --pages.
        std::vector<PageInfo> pages;
        std::vector<int> project_indexes;
        for (unsigned i = 0; i < page_sequence.numPages(); i++)
        {
            if (selection.count(page_sequence.pageAt(i).id()) != 0)
            {
                pages.push_back(page_sequence.pageAt(i));
                project_indexes.push_back(int(i));
            }
        }
        int const num_pages = int(pages.size());
        if (json)
        {
            QJsonObject ev;
            ev["event"] = QStringLiteral("stage_start");
            ev["stage"] = j + 1;
            ev["name"] = stageName(j);
            ev["pages"] = num_pages;
            printJsonLine(ev);
        }

        std::mutex mutex;
        int failed_pages = 0;
        runPages(num_pages, threads, [&](int const i)
        {
            PageInfo const& page = pages[i];
            QJsonObject ev;
            if (json)
            {
                ev["stage"] = j + 1;
                ev["name"] = stageName(j);
                ev["index"] = project_indexes[i];
                ev["pages"] = num_pages;
                ev["image"] = QFileInfo(page.imageId().filePath()).fileName();
                if (page.imageId().isMultiPageFile())
                {
                    ev["image_page"] = page.imageId().page();
                }
                ev["side"] = page.id().subPageAsString();
            }

            IntrusivePtr<LoadFileTask> bgTask;
            {
                // createCompositeTask() changes the debug member, and the output lines must not mix.
                std::lock_guard<std::mutex> const lock(mutex);
                if (cli.isVerbose())
                    std::cout << "\tProcessing: " << page.imageId().filePath().toLocal8Bit().constData() << "\n";
                bgTask = createCompositeTask(page, j);
            }
            try
            {
                (*bgTask)();
            }
            catch (std::exception const& e)
            {
                std::lock_guard<std::mutex> const lock(mutex);
                ++m_pageErrors;
                if (json)
                {
                    ev["event"] = QStringLiteral("page_error");
                    ev["error"] = QString::fromLocal8Bit(e.what());
                    printJsonLine(ev);
                }
                throw;
            }

            std::lock_guard<std::mutex> const lock(mutex);
            if (bgTask->loadFailed())
            {
                std::cerr << "Error: The image cannot be loaded: "
                          << QDir::toNativeSeparators(QFileInfo(page.imageId().filePath()).absoluteFilePath()).toLocal8Bit().constData();
                if (page.imageId().isMultiPageFile())
                {
                    std::cerr << " (page " << page.imageId().page() << ")";
                }
                std::cerr << std::endl;
                ++failed_pages;
                ++m_pageErrors;
            }
            if (!json)
            {
                return;
            }
            if (bgTask->loadFailed())
            {
                ev["event"] = QStringLiteral("page_error");
                ev["error"] = QStringLiteral("cannot load the image");
            }
            else
            {
                ev["event"] = QStringLiteral("page_done");
                QJsonObject const res(pageResult(j, page.id()));
                for (QJsonObject::const_iterator it = res.constBegin(); it != res.constEnd(); ++it)
                {
                    ev.insert(it.key(), it.value());
                }
            }
            printJsonLine(ev);
        });
        if (failed_pages > 0)
        {
            throw PageLoadError(
                "Error: " + std::to_string(failed_pages) + " page(s) failed because their images cannot be loaded."
            );
        }

        if (check_agg_size &&
                agg_size_before != m_ptrStages->pageLayoutFilter()->getSettings()->getAggregateHardSize())
        {
            std::cerr << "Warning: the aggregate page size changed. The pages that are not in --pages"
                      << " keep their old output size. Run stages 5-6 on all pages to make the sizes equal again."
                      << std::endl;
        }
        else if (check_output_agg_size &&
                 agg_size_before != m_ptrStages->pageLayoutFilter()->getSettings()->getAggregateHardSize())
        {
            std::cerr << "Warning: the aggregate page size changed in stage 6, because some pages had no current"
                      << " page layout settings. Some pages can have the old output size. Run stages 5-6 again."
                      << std::endl;
        }
    }
}

int
ConsoleBatch::renderPreviews(QString const& directory, int const max_size)
{
    CommandLine const& cli = CommandLine::get();
    QDir const dir(directory);
    if (!dir.mkpath("."))
    {
        throw std::runtime_error("Error: Unable to create the preview directory.");
    }

    std::shared_ptr<AcceleratableOperations> accel_ops;
    if (m_pAccelerationProvider)
    {
        accel_ops = m_pAccelerationProvider->getOperations();
    }
    if (!accel_ops)
    {
        throw std::runtime_error("Error: The image operations are not available, so the CLI cannot render previews.");
    }

    int failures = 0;
    std::mutex mutex;
    auto const render_page = [&](PageInfo const& page, QImage& image)
    {
        // The cache tasks, the file names and the messages use data that all pages share.
        std::unique_lock<std::mutex> lock(mutex);
        QString const file_name(
            QFileInfo(m_outFileNameGen.fileNameFor(page.id())).completeBaseName() + ".png"
        );

        // A run that ends before filter 4 is valid, so a page without a current content box is a note, not an error.
        PreviewCollector collector;
        if (!collectContentBox(*m_ptrStages, page, collector))
        {
            std::cerr << "Note: no preview for " << file_name.toLocal8Bit().constData()
                      << ", because filters 1-4 are not complete for this page." << std::endl;
            return;
        }

        // The two pages of a split image use the same image, thus load it one time only.
        lock.unlock();
        if (image.isNull())
        {
            image = ImageLoader::load(page.imageId());
        }
        if (image.isNull())
        {
            lock.lock();
            std::cerr << "Unable to load " << page.imageId().filePath().toLocal8Bit().constData() << std::endl;
            ++failures;
            return;
        }

        QImage const preview(
            renderPreview(image, collector.xform(), collector.contentBox(), max_size, accel_ops)
        );
        QString const path(dir.filePath(file_name));
        bool const saved = preview.save(path, "PNG");
        lock.lock();
        if (!saved)
        {
            std::cerr << "Unable to write " << path.toLocal8Bit().constData() << std::endl;
            ++failures;
        }
        else if (cli.isVerbose())
        {
            std::cout << "Preview: " << path.toLocal8Bit().constData() << "\n";
        }
    };

    // The two pages of a split image stay in one thread, so that they can use one loaded image.
    std::vector<std::vector<PageInfo> > images;
    PageSequence const pages = m_ptrPages->toPageSequence(PAGE_VIEW);
    std::set<PageId> const selection = selectedPages(pages);
    for (unsigned i = 0; i < pages.numPages(); i++)
    {
        PageInfo const page = pages.pageAt(i);
        if (selection.count(page.id()) == 0)
        {
            continue;
        }
        if (images.empty() || !(images.back().front().imageId() == page.imageId()))
        {
            images.emplace_back();
        }
        images.back().push_back(page);
    }
    // A preview is not larger than the scan, so the scaling factor of the output does not matter here.
    int const threads = threadCount(cli, *m_ptrPages, m_outFileNameGen, false, 1.0, freeMemoryBytes());
    runPages(int(images.size()), threads, [&](int const index)
    {
        QImage image;
        for (PageInfo const& page : images[index])
        {
            render_page(page, image);
        }
    });

    return failures;
}

void
ConsoleBatch::parsePageFilter(QString const& value, bool const split_in_run)
{
    static QRegularExpression const index_rx("^#?(\\d+)(?:-(\\d+))?$");
    static QRegularExpression const file_rx("^(.+?)(?::([LRlr]))?$");
#ifdef _WIN32
    Qt::CaseSensitivity const cs = Qt::CaseInsensitive;
#else
    Qt::CaseSensitivity const cs = Qt::CaseSensitive;
#endif

    PageSequence const pages = m_ptrPages->toPageSequence(PAGE_VIEW);
    QStringList unknown;
    QStringList ambiguous;
    QStringList not_split;
    for (QString const& raw : value.split(';', QStringSkipEmptyParts))
    {
        QString const item(raw.trimmed());
        if (item.isEmpty())
        {
            continue;
        }
        bool found = false;
        QRegularExpressionMatch const index_m(index_rx.match(item));
        if (index_m.hasMatch())
        {
            if (!item.startsWith('#'))
            {
                // A bare number that is also the name of an image file without its extension is probably a file, not an index.
                for (unsigned i = 0; i < pages.numPages(); i++)
                {
                    if (QFileInfo(pages.pageAt(i).imageId().filePath()).completeBaseName().compare(item, cs) == 0)
                    {
                        ambiguous.append(item);
                        break;
                    }
                }
            }
            bool first_ok = false;
            bool last_ok = true;
            qulonglong const first = index_m.captured(1).toULongLong(&first_ok);
            qulonglong const last = index_m.captured(2).isEmpty()
                                    ? first : index_m.captured(2).toULongLong(&last_ok);
            if (first_ok && last_ok && first <= last && last < pages.numPages())
            {
                for (qulonglong i = first; i <= last; ++i)
                {
                    PageId const& id = pages.pageAt(size_t(i)).id();
                    // Select the image, so that both halves stay selected if page_split cuts it in two later.
                    if (id.subPage() == PageId::SINGLE_PAGE)
                    {
                        m_filterImages.insert(id.imageId());
                    }
                    else
                    {
                        m_filterPages.insert(id);
                    }
                }
                found = true;
            }
        }
        else
        {
            QRegularExpressionMatch const file_m(file_rx.match(item));
            QString want(QDir::cleanPath(QDir::fromNativeSeparators(file_m.captured(1))));
            while (want.startsWith("../"))
            {
                want.remove(0, 3);
            }
            QChar const side = file_m.captured(2).isEmpty() ? QChar() : file_m.captured(2).toUpper().at(0);
            // The pages of a multi-page file have one ImageId each, so count the files.
            std::set<QString> matched_files;
            for (unsigned i = 0; i < pages.numPages(); i++)
            {
                PageInfo const& page = pages.pageAt(i);
                // Compare the full path, because two scans in different folders can have the same name.
                QString const file_path(QDir::fromNativeSeparators(page.imageId().filePath()));
                bool const same_file = want.contains('/')
                                       ? (file_path.compare(want, cs) == 0 ||
                                          file_path.endsWith(QChar('/') + want, cs))
                                       : want.compare(QFileInfo(file_path).fileName(), cs) == 0;
                if (!same_file)
                {
                    continue;
                }
                matched_files.insert(file_path);
                PageId::SubPage const sub_page = page.id().subPage();
                if (side.isNull())
                {
                    m_filterImages.insert(page.imageId());
                    found = true;
                }
                else if (sub_page == PageId::SINGLE_PAGE)
                {
                    // When filter 2 can split the image in this run, an entry for one half selects both halves.
                    if (split_in_run)
                    {
                        m_filterImages.insert(page.imageId());
                        found = true;
                    }
                    else if (!not_split.contains(item))
                    {
                        not_split.append(item);
                    }
                }
                else if ((side == 'L' && sub_page == PageId::LEFT_PAGE) ||
                         (side == 'R' && sub_page == PageId::RIGHT_PAGE))
                {
                    m_filterPages.insert(page.id());
                    found = true;
                }
            }
            if (matched_files.size() > 1)
            {
                ambiguous.append(item);
            }
        }
        if (!found && !not_split.contains(item))
        {
            unknown.append(item);
        }
    }

    if (!not_split.isEmpty())
    {
        throw std::runtime_error(
            ("Error: --pages: \"" + not_split.join("\", \"")
             + "\" is not split into halves; give the file without :L or :R, or include filter 2 in the run").toLocal8Bit().constData()
        );
    }
    if (!unknown.isEmpty())
    {
        throw std::runtime_error(
            ("Error: --pages: no page matches \"" + unknown.join("\", \"") + "\"").toLocal8Bit().constData()
        );
    }
    if (!ambiguous.isEmpty())
    {
        throw std::runtime_error(
            ("Error: --pages: more than one image matches \"" + ambiguous.join("\", \"")
             + "\"; give a longer path, or #<index> for a page index").toLocal8Bit().constData()
        );
    }
    if (m_filterPages.empty() && m_filterImages.empty())
    {
        throw std::runtime_error("Error: --pages: the list is empty");
    }
    m_hasPageFilter = true;
}

std::set<PageId>
ConsoleBatch::selectedPages(PageSequence const& pages) const
{
    std::set<PageId> const current = pages.selectAll();
    if (!m_hasPageFilter)
    {
        return current;
    }

    // A half that this run removed with a new split must not drop its image from the selection.
    std::set<ImageId> images(m_filterImages);
    for (PageId const& id : m_filterPages)
    {
        if (current.count(id) == 0)
        {
            images.insert(id.imageId());
        }
    }

    std::set<PageId> selection;
    for (PageId const& id : current)
    {
        if (m_filterPages.count(id) != 0 || images.count(id.imageId()) != 0)
        {
            selection.insert(id);
        }
    }
    return selection;
}

bool
ConsoleBatch::saveProject(QString const project_file)
{
    PageSequence const pages(m_ptrPages->toPageSequence(PAGE_VIEW));
    // A project without pages has no page to select, and pageAt() throws for it.
    if (pages.numPages() == 0)
    {
        std::cerr << "The project has no pages, so the CLI does not save it." << std::endl;
        return false;
    }
    PageInfo fpage = pages.pageAt(0);
    SelectedPage sPage(fpage.id(), IMAGE_VIEW);
    ProjectWriter writer(m_ptrPages, sPage, m_outFileNameGen);
    if (!writer.write(project_file, m_ptrStages->filters()))
    {
        std::cerr << "Error: Cannot write the project file: " << project_file.toLocal8Bit().constData() << std::endl;
        return false;
    }
    return true;
}

int
ConsoleBatch::pageCount() const
{
    return int(m_ptrPages->toPageSequence(PAGE_VIEW).numPages());
}

void
ConsoleBatch::printJsonLine(QJsonObject const& obj)
{
    // The JSON goes to the C stdout stream because the CLI sends std::cout text to stderr in this mode.
    QByteArray const line(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    std::fwrite(line.constData(), 1, size_t(line.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

QString
ConsoleBatch::stageName(int idx) const
{
    if (idx == m_ptrStages->fixOrientationFilterIdx())
        return QStringLiteral("fix_orientation");
    else if (idx == m_ptrStages->pageSplitFilterIdx())
        return QStringLiteral("page_split");
    else if (idx == m_ptrStages->deskewFilterIdx())
        return QStringLiteral("deskew");
    else if (idx == m_ptrStages->selectContentFilterIdx())
        return QStringLiteral("select_content");
    else if (idx == m_ptrStages->pageLayoutFilterIdx())
        return QStringLiteral("page_layout");
    else if (idx == m_ptrStages->outputFilterIdx())
        return QStringLiteral("output");
    return QString();
}

QJsonObject
ConsoleBatch::pageResult(int idx, PageId const& page_id) const
{
    QJsonObject res;
    if (idx == m_ptrStages->fixOrientationFilterIdx())
    {
        res["rotation"] = m_ptrStages->fixOrientationFilter()->getSettings()
                          ->getRotationFor(page_id.imageId()).toDegrees();
    }
    else if (idx == m_ptrStages->pageSplitFilterIdx())
    {
        page_split::Settings::Record const record(
            m_ptrStages->pageSplitFilter()->getSettings()->getPageRecord(page_id.imageId()));
        page_split::Params const* params = record.params();
        if (params)
        {
            page_split::PageLayout const& layout = params->pageLayout();
            res["layout"] = page_split::layoutTypeToString(layout.toLayoutType());
            res["split_mode"] = modeToString(params->splitLineMode());
            res["sub_pages"] = layout.numSubPages();
            QJsonArray cutters;
            for (int i = 0; i < layout.numCutters(); ++i)
            {
                cutters.append(lineToJson(layout.cutterLine(i)));
            }
            res["cutters"] = cutters;
        }
        else
        {
            res["layout"] = page_split::layoutTypeToString(record.combinedLayoutType());
        }
    }
    else if (idx == m_ptrStages->deskewFilterIdx())
    {
        std::unique_ptr<deskew::Params> const params(
            m_ptrStages->deskewFilter()->getSettings()->getPageParams(page_id));
        if (params)
        {
            // The filter also corrects perspective and warp, so the type tells how to read the angle.
            res["distortion"] = params->distortionType().toString();
            res["angle"] = params->getParamsRotation().compensationAngleDeg();
            res["mode"] = modeToString(params->mode());
        }
    }
    else if (idx == m_ptrStages->selectContentFilterIdx())
    {
        std::unique_ptr<select_content::Params> const params(
            m_ptrStages->selectContentFilter()->getSettings()->getPageParams(page_id));
        if (params)
        {
            // The settings keep the box in image coordinates, so the cache tasks give the rectangle in the coordinates of filter 4.
            PageSequence const pages(m_ptrPages->toPageSequence(PAGE_VIEW));
            for (unsigned i = 0; i < pages.numPages(); i++)
            {
                PageInfo const& page = pages.pageAt(i);
                if (page.id() != page_id)
                {
                    continue;
                }
                PreviewCollector collector;
                if (collectContentBox(*m_ptrStages, page, collector) && collector.contentBox().isValid())
                {
                    res["content_rect"] = rectToJson(collector.contentBox().toTransformedRect(collector.xform()));
                }
                break;
            }
            res["mode"] = modeToString(params->mode());
        }
    }
    else if (idx == m_ptrStages->pageLayoutFilterIdx())
    {
        page_layout::Settings const* settings = m_ptrStages->pageLayoutFilter()->getSettings();
        RelativeMargins const margins(settings->getHardMargins(page_id));
        QJsonObject margins_json;
        // The CLI options give the margins in percent, so the JSON uses the same unit.
        margins_json["left"] = margins.left() * 100.0;
        margins_json["top"] = margins.top() * 100.0;
        margins_json["right"] = margins.right() * 100.0;
        margins_json["bottom"] = margins.bottom() * 100.0;
        res["margins_percent"] = margins_json;
        page_layout::Alignment const alignment(settings->getPageAlignment(page_id));
        QJsonObject align;
        align["vert"] = alignment.vertical() == page_layout::Alignment::TOP ? QStringLiteral("top")
                        : alignment.vertical() == page_layout::Alignment::BOTTOM ? QStringLiteral("bottom")
                        : QStringLiteral("vcenter");
        align["hor"] = alignment.horizontal() == page_layout::Alignment::LEFT ? QStringLiteral("left")
                       : alignment.horizontal() == page_layout::Alignment::RIGHT ? QStringLiteral("right")
                       : QStringLiteral("hcenter");
        // When the size match is off, the page keeps its own size, so "null" tells that the alignment has no effect.
        align["null"] = settings->getMatchSizeMode(page_id).get() == page_layout::MatchSizeMode::M_DISABLED;
        res["alignment"] = align;
    }
    else if (idx == m_ptrStages->outputFilterIdx())
    {
        output::Settings* const settings = m_ptrStages->outputFilter()->getSettings();
        output::Params const params(settings->getParams(page_id));
        res["output_file"] = m_outFileNameGen.filePathFor(page_id);
        // The output has no DPI setting, so the JSON gives the factor that sets the output size.
        res["scaling_factor"] = settings->scalingFactor();
        switch (params.colorParams().colorMode())
        {
        case output::ColorParams::BLACK_AND_WHITE:
            res["color_mode"] = QStringLiteral("bw");
            break;
        case output::ColorParams::COLOR_GRAYSCALE:
            res["color_mode"] = QStringLiteral("colorOrGray");
            break;
        case output::ColorParams::MIXED:
            res["color_mode"] = QStringLiteral("mixed");
            break;
        }
    }
    return res;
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
    IntrusivePtr<page_split::Filter> page_split = m_ptrStages->pageSplitFilter();
    CommandLine const& cli = CommandLine::get();

    // PAGE SPLIT
    if (cli.hasLayout())
    {
        if (!m_hasPageFilter)
        {
            page_split->getSettings()->setLayoutTypeForAllPages(cli.getLayout());
        }
        else
        {
            // Same update for each image as the "apply to" dialog of the GUI, because pages outside --pages must keep their layout.
            page_split::Settings::UpdateAction update;
            update.setLayoutType(cli.getLayout());
            if (cli.getLayout() == page_split::AUTO_LAYOUT_TYPE)
            {
                update.clearParams();
            }
            for (PageId const& page : allPages)
            {
                page_split->getSettings()->updatePage(page.imageId(), update);
            }
        }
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
        std::unique_ptr<deskew::Params> params(deskew->getSettings()->getPageParams(page));
        // The dewarping options look at the type that the page had before the rotation options changed it.
        deskew::DistortionType const origType = params ? params->distortionType() : deskew::Params::defaultDistortionType();
        if ((cli.hasDeskewAngle() || cli.hasDeskew()) && params)
        {
            // New params with empty dependencies never match the page, so the filter would drop the angle and the manual curves.
            deskew::ParamsRotation& paramsRotation = params->getParamsRotation();
            if (cli.hasDeskewAngle())
            {
                paramsRotation.setCompensationAngleDeg(cli.getDeskewAngle());
                paramsRotation.setMode(MODE_MANUAL);
            }
            else if (cli.isDeskewManual())
            {
                paramsRotation.setMode(MODE_MANUAL);
            }
            else
            {
                paramsRotation.invalidate();
            }
            params->setDistortionType(deskew::DistortionType::ROTATION);
            deskew->getSettings()->setPageParams(page, *params);
        }
        else if (cli.hasDeskewAngle() || cli.hasDeskew())
        {
            double angle = 0.0;
            if (cli.hasDeskewAngle())
                angle = cli.getDeskewAngle();
            deskew::Dependencies deps(QPolygonF()/*XXX*/, rotation);
            params.reset(new deskew::Params(deps));
            params->setDistortionType(deskew::DistortionType::ROTATION);
            params->getParamsRotation().setCompensationAngleDeg(angle);
            deskew->getSettings()->setPageParams(page, *params);
        }

        if (cli.hasDewarping() || cli.hasDepthPerception())
        {
            if (!params)
                params.reset(new deskew::Params(deskew::Dependencies()));

            if (cli.hasDewarping())
            {
                if (cli.getDewarpingMode() == deskew::DewarpingMode::AUTO)
                {
                    deskew::ParamsDewarping& dewarping = params->getParamsDewarping();
                    // An old model may not fit the current page, but a warp page and curves set by hand stay as they are.
                    if (origType != deskew::DistortionType::WARP && dewarping.mode() != MODE_MANUAL)
                        dewarping.setDistortionModel(dewarping::DistortionModel());
                    params->setDistortionType(deskew::DistortionType::WARP);
                }
                else if (params->distortionType() == deskew::DistortionType::WARP)
                {
                    params->setDistortionType(deskew::Params::defaultDistortionType());
                }
            }

            if (cli.hasDepthPerception())
                params->getParamsDewarping().setDepthPerception(cli.getDepthPerception());

            deskew->getSettings()->setPageParams(page, *params);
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
        if (cli.hasContentRect() || !cli.isContentDetectionEnabled())
        {
            // The task sets the box only for a page without params, because the box needs the image transform of the page.
            select_content->getSettings()->clearPageParams(page);
        }
    }
}

// A fold-out or a cover keeps its own size, because its image ratio differs from most pages.
static bool
hasUsualAspectRatio(PageId const& page, QMap<PageId, double> const& ratios, double const tolerance)
{
    // The image size is unknown before the first load of the page, so such a page keeps its mode.
    if (!ratios.contains(page))
        return true;
    double const ratio = ratios.value(page);
    int bad_diffs = 0;
    for (double const other : ratios)
    {
        if (std::fabs(ratio - other) > tolerance)
            ++bad_diffs;
    }
    return bad_diffs <= ratios.size() / 2;
}

void
ConsoleBatch::setupPageLayout(std::set<PageId> allPages)
{
    IntrusivePtr<page_layout::Filter> page_layout = m_ptrStages->pageLayoutFilter();
    CommandLine const& cli = CommandLine::get();
    QMap<PageId, double> aspect_ratios;
    if (cli.hasMatchLayoutTolerance())
    {
        PageSequence const pages(m_ptrPages->toPageSequence(PAGE_VIEW));
        for (size_t i = 0; i < pages.numPages(); ++i)
        {
            QSize const size(pages.pageAt(i).metadata().size());
            if (size.width() > 0 && size.height() > 0)
                aspect_ratios[pages.pageAt(i).id()] = double(size.width()) / double(size.height());
        }
    }

    for (std::set<PageId>::iterator i=allPages.begin(); i!=allPages.end(); i++)
    {
        PageId page = *i;

        // PAGE LAYOUT FILTER
        if (cli.hasMatchLayout())
            page_layout->getSettings()->setMatchSizeMode(page, cli.getMatchLayout());
        if (cli.hasMatchLayoutTolerance() && !hasUsualAspectRatio(page, aspect_ratios, cli.getMatchLayoutTolerance()))
            page_layout->getSettings()->setMatchSizeMode(page, page_layout::MatchSizeMode(page_layout::MatchSizeMode::M_DISABLED));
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

    // A flag changes the project value, so a later run without the flag keeps the format.
    output::TiffOutputOptions tiff_options(output->getSettings()->tiffOptions());
    if (cli.hasTiffCompression())
        tiff_options.compression = cli.getTiffCompression();
    if (cli.hasTiffCompressionNonBW())
        tiff_options.compressionNonBW = cli.getTiffCompressionNonBW();
    output->getSettings()->setTiffOptions(tiff_options);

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

        if (cli.hasNormalizeIllumination() || cli.hasGrayscaleFirst())
        {
            output::ColorGrayscaleOptions cgo(colorParams.colorGrayscaleOptions());
            if (cli.hasNormalizeIllumination())
                cgo.setNormalizeCoef(cli.getNormalizeIllumination());
            if (cli.hasGrayscaleFirst())
                cgo.setflgGrayScale(cli.getGrayscaleFirst());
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
