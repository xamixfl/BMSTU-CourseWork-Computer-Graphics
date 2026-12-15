#pragma once

#include "render.h"

#include <QImage>
#include <QSize>
#include <QString>

#include <memory>
#include <optional>
#include <stop_token>

class Models {
public:
    Models();
    ~Models();
    Models(const Models &) = delete;
    Models &operator=(const Models &) = delete;

    const ModelLibrary &get() const { return library_; }

private:
    ModelLibrary library_{};
};

class WorldCache {
public:
    WorldCache() = default;
    ~WorldCache();
    WorldCache(const WorldCache &) = delete;
    WorldCache &operator=(const WorldCache &) = delete;

    const World *prepare(const ModelLibrary &library, const Scene &scene);

private:
    World world_{};
    std::optional<uint64_t> revision_;
};

struct Frame {
    QImage image;
    double milliseconds{};
    bool coincidentLight{};
};

using FramePtr = std::shared_ptr<const Frame>;

FramePtr renderFrame(const World &world, const Scene &scene, QSize size, std::stop_token stop = {});
bool savePng(const Frame &frame, const QString &path, QString *error = nullptr);
