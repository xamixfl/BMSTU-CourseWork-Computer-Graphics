#pragma once

#include "frame.hpp"

#include <QFutureWatcher>
#include <QMainWindow>
#include <QPointF>

#include <array>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTabWidget;
class QVBoxLayout;
class Viewport;

class Editor : public QMainWindow {
public:
    Editor();
    ~Editor() override;

private:
    using Fields = std::array<QLineEdit *, 3>;
    using Labels = std::array<QString, 3>;

    struct Request {
        Scene scene;
        QSize size;
        uint64_t generation;
    };

    QWidget *buildObjects();
    QWidget *buildLights();
    QWidget *buildCamera();
    Fields buildFields(QVBoxLayout *layout, const QString &title, const QString &id,
                       const Labels &labels);
    std::optional<Vec3> readFields(const Fields &fields);
    void fieldError(QLineEdit *field, const QString &message);
    void refreshObjects(int selected);
    void refreshLights(int selected);
    void refreshObjectForm();
    void refreshLightForm();
    void refreshCamera();
    void resetDemo();
    void applyObject();
    void applyLight();
    void applyCamera();
    void chooseColor(uint32_t &draft, QPushButton *button);
    void selectAt(QPointF relative);
    void orbit(QPointF delta);
    void zoom(double steps);
    void cameraChanged();
    void queueFrame();
    void startFrame();
    void acceptFrame();
    void saveFrame();
    void setStatus(const QString &message, bool warning = false);

    Models models_;
    WorldCache cache_;
    Scene scene_{};
    Camera orbitCamera_{};
    FramePtr frame_;
    QFutureWatcher<FramePtr> watcher_;
    std::stop_source stop_;
    std::optional<Request> pending_;
    uint64_t generation_{0}, runningGeneration_{0}, frameGeneration_{0};
    bool running_{false}, edited_{false};

    Viewport *view_{};
    QTabWidget *tabs_{};
    QListWidget *objects_{}, *lights_{};
    QWidget *objectForm_{}, *lightForm_{}, *objectMaterial_{};
    QLabel *objectName_{}, *status_{}, *counts_{};
    QComboBox *resolution_{}, *finish_{};
    QPushButton *save_{}, *removeObject_{}, *removeLight_{}, *objectColor_{}, *lightColor_{};
    uint32_t objectDraft_{}, lightDraft_{};
    Fields objectPosition_{}, objectRotation_{}, objectScale_{};
    Fields lightPosition_{}, lightDirection_{}, lightBeam_{};
    Fields cameraEye_{}, cameraTarget_{};
};
