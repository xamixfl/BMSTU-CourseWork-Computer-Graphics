#include "editor.hpp"
#include "viewport.hpp"

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QtTest>

class PortTest : public QObject {
    Q_OBJECT

private slots:
    void frameMatchesCore();
    void editorUsesLatestScene();
};

void PortTest::frameMatchesCore()
{
    Models models;
    Scene scene{};
    scene_demo(&scene);
    WorldCache cache;
    const World *world = cache.prepare(models.get(), scene);
    QVERIFY(world);
    const QSize size(96, 54);
    const FramePtr frame = renderFrame(*world, scene, size);
    QVERIFY(frame);
    QCOMPARE(frame->image.size(), size);

    RenderView view{};
    render_view_init(&view, world, &scene);
    RayScratch scratch{};
    QVERIFY(ray_scratch_init(&scratch, world));
    std::array<uint32_t, 96> row{};
    bool same = true;
    for (int y = 0; y < size.height(); ++y) {
        render_row(&view, &scratch, row.data(), size.width(), size.height(), y);
        for (int x = 0; x < size.width(); ++x)
            same = same && frame->image.pixel(x, y) == (row[x] | UINT32_C(0xff000000));
    }
    ray_scratch_free(&scratch);
    QVERIFY(same);

    std::stop_source cancelled;
    cancelled.request_stop();
    QVERIFY(!renderFrame(*world, scene, size, cancelled.get_token()));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("Театральная сцена.png"));
    QVERIFY(savePng(*frame, path));
    QCOMPARE(QImage(path).convertToFormat(QImage::Format_RGB32), frame->image);
}

void PortTest::editorUsesLatestScene()
{
    Editor editor;
    editor.setAttribute(Qt::WA_DontShowOnScreen);
    editor.show();
    auto *save = editor.findChild<QPushButton *>(QStringLiteral("saveFrame"));
    auto *status = editor.findChild<QLabel *>(QStringLiteral("frameStatus"));
    auto *objects = editor.findChild<QListWidget *>(QStringLiteral("objects"));
    auto *scale = editor.findChild<QLineEdit *>(QStringLiteral("objectScale0"));
    auto *finish = editor.findChild<QComboBox *>(QStringLiteral("objectFinish"));
    auto *applyObject = editor.findChild<QPushButton *>(QStringLiteral("applyObject"));
    auto *add = editor.findChild<QPushButton *>(QStringLiteral("addObject"));
    auto *remove = editor.findChild<QPushButton *>(QStringLiteral("removeObject"));
    QVERIFY(save && status && objects && scale && finish && applyObject && add && remove);
    QTRY_VERIFY_WITH_TIMEOUT(save->isEnabled(), 15000);
    QCOMPARE(objects->count(), 14);
    scale->setText(QStringLiteral("0"));
    applyObject->click();
    QVERIFY(status->text().contains(QStringLiteral("Масштаб")));
    QVERIFY(save->isEnabled());
    objects->setCurrentRow(7);
    objects->setCurrentRow(6);
    QCOMPARE(scale->text(), QStringLiteral("1"));

    scale->setText(QStringLiteral("1,2"));
    finish->setCurrentIndex(FINISH_GLASS);
    applyObject->click();
    QVERIFY(!save->isEnabled());
    objects->setCurrentRow(7);
    objects->setCurrentRow(6);
    QCOMPARE(scale->text(), QStringLiteral("1.2"));
    QCOMPARE(finish->currentIndex(), int(FINISH_GLASS));
    QCOMPARE(add->menu()->actions().size(), qsizetype(MODEL_COUNT));
    add->menu()->actions().at(MODEL_MIC)->trigger();
    QCOMPARE(objects->count(), 15);
    remove->click();
    QCOMPARE(objects->count(), 14);

    auto *tabs = editor.findChild<QTabWidget *>(QStringLiteral("inspector"));
    auto *lights = editor.findChild<QListWidget *>(QStringLiteral("lights"));
    auto *addLight = editor.findChild<QPushButton *>(QStringLiteral("addLight"));
    auto *removeLight = editor.findChild<QPushButton *>(QStringLiteral("removeLight"));
    auto *applyLight = editor.findChild<QPushButton *>(QStringLiteral("applyLight"));
    auto *power = editor.findChild<QLineEdit *>(QStringLiteral("lightBeam0"));
    auto *resolution = editor.findChild<QComboBox *>(QStringLiteral("resolution"));
    QVERIFY(tabs && lights && addLight && removeLight && applyLight && power && resolution);
    tabs->setCurrentIndex(1);
    addLight->click();
    QCOMPARE(lights->count(), 4);
    power->setText(QStringLiteral("14"));
    applyLight->click();
    lights->setCurrentRow(0);
    lights->setCurrentRow(3);
    QCOMPARE(power->text(), QStringLiteral("14"));
    removeLight->click();
    QCOMPARE(lights->count(), 3);

    auto *eye = editor.findChild<QLineEdit *>(QStringLiteral("cameraEye0"));
    auto *applyCamera = editor.findChild<QPushButton *>(QStringLiteral("applyCamera"));
    QVERIFY(eye && applyCamera);
    tabs->setCurrentIndex(2);
    eye->setText(QStringLiteral("4.1"));
    applyCamera->click();
    QCOMPARE(eye->text(), QStringLiteral("4.1"));
    resolution->setCurrentIndex(2);
    resolution->setCurrentIndex(0);
    QVERIFY(!save->isEnabled());
    QTRY_VERIFY_WITH_TIMEOUT(save->isEnabled(), 15000);
    QVERIFY(status->text().contains(QStringLiteral("640 × 360")));

    const QString screenshot = qEnvironmentVariable("SCENOGRAPH_TEST_SCREENSHOT");
    if (!screenshot.isEmpty()) {
        tabs->setCurrentIndex(0);
        QApplication::processEvents();
        QVERIFY(editor.grab().save(screenshot));
    }
}

QTEST_MAIN(PortTest)
#include "qt_port_test.moc"
