#include "editor.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QMessageBox>
#include <QStringList>

#include <new>
#include <string_view>

namespace {

bool validDimension(int value)
{
    return value >= 1 && value <= 4096;
}

int renderCommand(const QStringList &arguments)
{
    if ((arguments.size() != 3 && arguments.size() != 5)
        || arguments[1] != QStringLiteral("--render") || arguments[2].isEmpty())
        return 2;
    QSize size(960, 540);
    if (arguments.size() == 5) {
        bool widthOk = false, heightOk = false;
        const int width = arguments[3].toInt(&widthOk);
        const int height = arguments[4].toInt(&heightOk);
        if (!widthOk || !heightOk || !validDimension(width) || !validDimension(height))
            return 2;
        size = QSize(width, height);
    }

    Models models;
    Scene scene{};
    scene_demo(&scene);
    WorldCache cache;
    const World *world = cache.prepare(models.get(), scene);
    const FramePtr frame = world ? renderFrame(*world, scene, size) : FramePtr{};
    return frame && savePng(*frame, arguments[2]) ? 0 : 3;
}

} 

int main(int argc, char **argv)
{
    if (argc > 1 && std::string_view(argv[1]) == "--render") {
        QCoreApplication app(argc, argv);
        try {
            return renderCommand(app.arguments());
        } catch (const std::bad_alloc &) {
            return 3;
        }
    }

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Сценограф"));
    try {
        Editor editor;
        editor.show();
        return app.exec();
    } catch (const std::bad_alloc &) {
        QMessageBox::critical(nullptr, QStringLiteral("Сценограф"),
                              QStringLiteral("Не удалось подготовить модели сцены."));
        return 3;
    }
}
