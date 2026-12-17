#include "frame.hpp"

#include <QImageWriter>
#include <QSaveFile>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <new>
#include <system_error>
#include <thread>
#include <vector>

Models::Models()
{
    if (!models_init(&library_))
        throw std::bad_alloc();
}

Models::~Models()
{
    models_free(&library_);
}

WorldCache::~WorldCache()
{
    world_free(&world_);
}

const World *WorldCache::prepare(const ModelLibrary &library, const Scene &scene)
{

    if (revision_ != scene.geometry_revision) {
        if (!world_prepare(&world_, &library, &scene))
            return nullptr;
        revision_ = scene.geometry_revision;
    }
    return &world_;
}

FramePtr renderFrame(const World &world, const Scene &scene, QSize size, std::stop_token stop)
try {
    if (stop.stop_requested() || size.width() <= 0 || size.height() <= 0)
        return {};

    auto frame = std::make_shared<Frame>();
    frame->image = QImage(size, QImage::Format_RGB32);
    if (frame->image.isNull())
        return {};

    auto *pixels = frame->image.bits();
    const qsizetype stride = frame->image.bytesPerLine();
    const auto start = std::chrono::steady_clock::now();

    RenderView view{};
    render_view_init(&view, &world, &scene);

    std::atomic_int nextRow{ 0 };
    std::atomic_bool scratchFailed{ false }, coincidentLight{ false };

    auto fillRows = [&] {
        RayScratch scratch{};
        if (!ray_scratch_init(&scratch, &world)) {
            scratchFailed.store(true, std::memory_order_relaxed);
            return;
        }

        while (!stop.stop_requested() && !scratchFailed.load(std::memory_order_relaxed)) {
            const int y = nextRow.fetch_add(1, std::memory_order_relaxed);
            if (y >= size.height())
                break;

            auto *row = reinterpret_cast<uint32_t *>(pixels + y * stride);
            render_row(&view, &scratch, row, size.width(), size.height(), y);

            for (int x = 0; x < size.width(); ++x)
                row[x] |= UINT32_C(0xff000000);
        }

        if (scratch.coincident_light)
            coincidentLight.store(true, std::memory_order_relaxed);
        ray_scratch_free(&scratch);
    };

    const unsigned limit = static_cast<unsigned>(std::min(size.height(), 12));
    const unsigned threadCount = std::clamp(std::thread::hardware_concurrency(), 1u, limit);
    std::vector<std::jthread> workers;
    workers.reserve(threadCount - 1);

    for (unsigned i = 1; i < threadCount; ++i) {
        try {
            workers.emplace_back(fillRows);
        } catch (const std::system_error &) {
            break;
        }
    }

    fillRows();
    for (auto &worker : workers)
        worker.join();

    if (stop.stop_requested() || scratchFailed.load(std::memory_order_relaxed))
        return {};

    frame->coincidentLight = coincidentLight.load(std::memory_order_relaxed);
    frame->milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
            .count();
    return frame;
} catch (const std::bad_alloc &) {
    return {};
}

bool savePng(const Frame &frame, const QString &path, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }

    QImageWriter writer(&file, "png");
    if (!writer.write(frame.image)) {
        if (error)
            *error = writer.errorString();
        return false;
    }

    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}
