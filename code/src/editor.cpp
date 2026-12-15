#include "editor.hpp"
#include "viewport.hpp"

#include <QAction>
#include <QColorDialog>
#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QtConcurrentRun>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

const std::array<QSize, 3> sizes{{{640, 360}, {960, 540}, {1600, 900}}};
const std::array<QString, 3> axes{{QStringLiteral("X"), QStringLiteral("Y"), QStringLiteral("Z")}};

const char *styles = R"(
    QWidget#workspace { background: #141922; }
    QFrame#preview, QTabWidget::pane { background: #1b212c; border: 1px solid #354151; }
    QLabel { color: #edf1f7; }
    QLabel#title { font-size: 24px; font-weight: 600; }
    QLabel[muted="true"] { color: #acbacc; }
    QLabel[heading="true"] { font-weight: 600; }
    QPushButton, QComboBox, QLineEdit, QListWidget {
        background: #232c3a; color: #edf1f7; border: 1px solid #465367;
        border-radius: 4px; padding: 5px 8px; selection-background-color: #3a526e;
        selection-color: #ffffff;
    }
    QPushButton:hover, QComboBox:hover { background: #303e51; }
    QPushButton:focus, QComboBox:focus, QLineEdit:focus, QTabBar::tab:focus {
        border: 1px solid #ecb77b;
    }
    QPushButton[primary="true"] { background: #ecb77b; color: #251b15; font-weight: 600; }
    QPushButton[primary="true"]:hover { background: #f5c995; }
    QPushButton:disabled, QPushButton[primary="true"]:disabled {
        background: #232c3a; color: #8b9ab0;
    }
    QComboBox QAbstractItemView, QMenu { background: #232c3a; color: #edf1f7; }
    QTabBar::tab {
        background: #1b212c; color: #acbacc; border: 1px solid #354151;
        padding: 7px 12px; min-width: 62px;
    }
    QTabBar::tab:selected { background: #232c3a; color: #ecb77b; }
    QScrollArea { border: none; background: transparent; }
)";

QLabel *muted(const QString &text)
{
    auto *label = new QLabel(text);
    label->setProperty("muted", true);
    return label;
}

QPushButton *actionButton(const QString &text, const char *id, bool primary = false)
{
    auto *button = new QPushButton(text);
    button->setObjectName(QLatin1String(id));
    if (primary)
        button->setProperty("primary", true);
    return button;
}

void showValues(const std::array<QLineEdit *, 3> &fields, Vec3 values)
{
    const std::array components{values.x, values.y, values.z};
    for (size_t i = 0; i < fields.size(); ++i)
        fields[i]->setText(QString::number(components[i], 'g', 15));
}

void showColor(QPushButton *button, uint32_t rgb)
{
    QPixmap sample(14, 14);
    sample.fill(QColor::fromRgb(rgb));
    button->setIcon(QIcon(sample));
    button->setText(QStringLiteral("#%1").arg(rgb, 6, 16, QLatin1Char('0')).toUpper());
}

bool same(Vec3 a, Vec3 b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

QScrollArea *scrollPage(QWidget *page)
{
    auto *scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(page);
    scroll->viewport()->setAutoFillBackground(false);
    page->setAutoFillBackground(false);
    return scroll;
}

} // namespace

Editor::Editor()
{
    setWindowTitle(tr("Сценограф"));
    resize(1200, 730);
    setMinimumSize(780, 500);
    scene_demo(&scene_);

    auto *root = new QWidget;
    root->setObjectName(QStringLiteral("workspace"));
    root->setStyleSheet(QString::fromLatin1(styles));
    setCentralWidget(root);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(22, 16, 22, 12);
    layout->setSpacing(14);

    auto *bar = new QHBoxLayout;
    auto *title = new QLabel(tr("Сценограф"));
    title->setObjectName(QStringLiteral("title"));
    bar->addWidget(title);
    bar->addStretch();
    auto *preset = actionButton(tr("Демо-сцена"), "resetDemo");
    bar->addWidget(preset);
    resolution_ = new QComboBox;
    resolution_->setObjectName(QStringLiteral("resolution"));
    resolution_->setAccessibleName(tr("Разрешение кадра"));
    for (const QSize size : sizes)
        resolution_->addItem(tr("%1 × %2").arg(size.width()).arg(size.height()));
    bar->addWidget(resolution_);
    save_ = actionButton(tr("Сохранить PNG"), "saveFrame", true);
    bar->addWidget(save_);
    layout->addLayout(bar);

    auto *body = new QHBoxLayout;
    auto *preview = new QFrame;
    preview->setObjectName(QStringLiteral("preview"));
    auto *previewLayout = new QVBoxLayout(preview);
    previewLayout->setContentsMargins(12, 10, 12, 12);
    auto *viewTitle = new QLabel(tr("Вид из камеры"));
    viewTitle->setProperty("heading", true);
    previewLayout->addWidget(viewTitle);
    view_ = new Viewport;
    view_->setObjectName(QStringLiteral("viewport"));
    previewLayout->addWidget(view_, 1);
    previewLayout->addWidget(muted(tr("Перетащите кадр для обзора сцены. Колесо меняет расстояние.")));
    body->addWidget(preview, 1);

    tabs_ = new QTabWidget;
    tabs_->setObjectName(QStringLiteral("inspector"));
    tabs_->setFixedWidth(348);
    tabs_->addTab(scrollPage(buildObjects()), tr("Предметы"));
    tabs_->addTab(scrollPage(buildLights()), tr("Свет"));
    tabs_->addTab(scrollPage(buildCamera()), tr("Камера"));
    body->addWidget(tabs_);
    layout->addLayout(body, 1);

    auto *footer = new QHBoxLayout;
    status_ = muted({});
    status_->setObjectName(QStringLiteral("frameStatus"));
    status_->setWordWrap(true);
    footer->addWidget(status_, 1);
    counts_ = muted({});
    footer->addWidget(counts_);
    layout->addLayout(footer);

    connect(preset, &QPushButton::clicked, this, &Editor::resetDemo);
    connect(resolution_, &QComboBox::currentIndexChanged, this, &Editor::queueFrame);
    connect(save_, &QPushButton::clicked, this, &Editor::saveFrame);
    connect(view_, &Viewport::picked, this, &Editor::selectAt);
    connect(view_, &Viewport::orbitStarted, this, [this] { orbitCamera_ = scene_.camera; });
    connect(view_, &Viewport::orbited, this, &Editor::orbit);
    connect(view_, &Viewport::zoomed, this, &Editor::zoom);
    connect(&watcher_, &QFutureWatcher<FramePtr>::finished, this, &Editor::acceptFrame);

    refreshObjects(6);
    refreshLights(0);
    refreshCamera();
    queueFrame();
}

Editor::~Editor()
{
    stop_.request_stop();
    watcher_.waitForFinished();
}

Editor::Fields Editor::buildFields(QVBoxLayout *layout, const QString &title, const QString &id,
                                  const Labels &labels)
{
    layout->addWidget(muted(title));
    auto *row = new QHBoxLayout;
    Fields fields{};
    for (size_t i = 0; i < fields.size(); ++i) {
        auto *field = new QLineEdit;
        field->setObjectName(id + QString::number(static_cast<int>(i)));
        field->setAccessibleName(labels[i]);
        field->setToolTip(labels[i]);
        field->setMaxLength(94);
        fields[i] = field;
        row->addWidget(field, 1);
    }
    layout->addLayout(row);
    return fields;
}

QWidget *Editor::buildObjects()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    objects_ = new QListWidget;
    objects_->setObjectName(QStringLiteral("objects"));
    objects_->setAccessibleName(tr("Предметы сцены"));
    objects_->setFixedHeight(132);
    layout->addWidget(objects_);

    auto *actions = new QHBoxLayout;
    auto *add = actionButton(tr("+ Предмет"), "addObject");
    auto *menu = new QMenu(add);
    for (int i = 0; i < MODEL_COUNT; ++i) {
        QAction *item = menu->addAction(QString::fromWCharArray(model_names[i]));
        connect(item, &QAction::triggered, this, [this, i] {
            if (!scene_add_object(&scene_, static_cast<Model>(i))) {
                setStatus(tr("Достигнут предел количества предметов."), true);
                return;
            }
            edited_ = true;
            refreshObjects(static_cast<int>(scene_.object_count) - 1);
            queueFrame();
        });
    }
    add->setMenu(menu);
    removeObject_ = actionButton(tr("Удалить"), "removeObject");
    actions->addWidget(add, 1);
    actions->addWidget(removeObject_, 1);
    layout->addLayout(actions);

    objectForm_ = new QWidget;
    auto *form = new QVBoxLayout(objectForm_);
    form->setContentsMargins(0, 6, 0, 0);
    objectName_ = new QLabel;
    objectName_->setProperty("heading", true);
    form->addWidget(objectName_);
    objectPosition_ = buildFields(form, tr("Положение XYZ, м"), QStringLiteral("objectPosition"), axes);
    objectRotation_ = buildFields(form, tr("Поворот XYZ, °"), QStringLiteral("objectRotation"), axes);
    objectScale_ = buildFields(form, tr("Масштаб XYZ"), QStringLiteral("objectScale"), axes);

    objectMaterial_ = new QWidget;
    auto *material = new QHBoxLayout(objectMaterial_);
    material->setContentsMargins(0, 2, 0, 2);
    auto *finishColumn = new QVBoxLayout;
    finishColumn->addWidget(muted(tr("Материал")));
    finish_ = new QComboBox;
    finish_->setObjectName(QStringLiteral("objectFinish"));
    finish_->setAccessibleName(tr("Материал предмета"));
    for (const auto *name : finish_names)
        finish_->addItem(QString::fromWCharArray(name));
    finishColumn->addWidget(finish_);
    material->addLayout(finishColumn, 1);
    auto *colorColumn = new QVBoxLayout;
    colorColumn->addWidget(muted(tr("Цвет")));
    objectColor_ = actionButton(tr("Цвет"), "objectColor");
    objectColor_->setAccessibleName(tr("Выбрать цвет предмета"));
    colorColumn->addWidget(objectColor_);
    material->addLayout(colorColumn, 1);
    form->addWidget(objectMaterial_);

    auto *apply = actionButton(tr("Применить"), "applyObject", true);
    form->addWidget(apply);
    layout->addWidget(objectForm_);
    layout->addStretch();

    connect(objects_, &QListWidget::currentRowChanged, this, &Editor::refreshObjectForm);
    connect(removeObject_, &QPushButton::clicked, this, [this] {
        const int row = objects_->currentRow();
        if (row < 0)
            return;
        scene_remove_object(&scene_, static_cast<size_t>(row));
        edited_ = true;
        refreshObjects(std::min(row, static_cast<int>(scene_.object_count) - 1));
        queueFrame();
    });
    connect(objectColor_, &QPushButton::clicked, this, [this] { chooseColor(objectDraft_, objectColor_); });
    connect(apply, &QPushButton::clicked, this, &Editor::applyObject);
    for (const auto &group : {objectPosition_, objectRotation_, objectScale_})
        for (auto *field : group)
            connect(field, &QLineEdit::returnPressed, this, &Editor::applyObject);
    return page;
}

QWidget *Editor::buildLights()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    lights_ = new QListWidget;
    lights_->setObjectName(QStringLiteral("lights"));
    lights_->setAccessibleName(tr("Прожекторы сцены"));
    lights_->setFixedHeight(132);
    layout->addWidget(lights_);

    auto *actions = new QHBoxLayout;
    auto *add = actionButton(tr("+ Прожектор"), "addLight");
    removeLight_ = actionButton(tr("Удалить"), "removeLight");
    actions->addWidget(add, 1);
    actions->addWidget(removeLight_, 1);
    layout->addLayout(actions);

    lightForm_ = new QWidget;
    auto *form = new QVBoxLayout(lightForm_);
    form->setContentsMargins(0, 6, 0, 0);
    lightPosition_ = buildFields(form, tr("Положение XYZ, м"), QStringLiteral("lightPosition"), axes);
    lightDirection_ = buildFields(form, tr("Ось света XYZ"), QStringLiteral("lightDirection"), axes);
    lightBeam_ = buildFields(form, tr("Сила света / Внутр. ° / Внеш. °"), QStringLiteral("lightBeam"),
                             {tr("Сила света"), tr("Внутренний полуугол"), tr("Внешний полуугол")});
    form->addWidget(muted(tr("Цвет")));
    lightColor_ = actionButton(tr("Цвет"), "lightColor");
    lightColor_->setAccessibleName(tr("Выбрать цвет прожектора"));
    form->addWidget(lightColor_);
    auto *apply = actionButton(tr("Применить"), "applyLight", true);
    form->addWidget(apply);
    layout->addWidget(lightForm_);
    layout->addStretch();

    connect(lights_, &QListWidget::currentRowChanged, this, &Editor::refreshLightForm);
    connect(add, &QPushButton::clicked, this, [this] {
        if (!scene_add_light(&scene_)) {
            setStatus(tr("Достигнут предел количества прожекторов."), true);
            return;
        }
        edited_ = true;
        refreshLights(static_cast<int>(scene_.light_count) - 1);
        queueFrame();
    });
    connect(removeLight_, &QPushButton::clicked, this, [this] {
        const int row = lights_->currentRow();
        if (row < 0)
            return;
        scene_remove_light(&scene_, static_cast<size_t>(row));
        edited_ = true;
        refreshLights(std::min(row, static_cast<int>(scene_.light_count) - 1));
        queueFrame();
    });
    connect(lightColor_, &QPushButton::clicked, this, [this] { chooseColor(lightDraft_, lightColor_); });
    connect(apply, &QPushButton::clicked, this, &Editor::applyLight);
    for (const auto &group : {lightPosition_, lightDirection_, lightBeam_})
        for (auto *field : group)
            connect(field, &QLineEdit::returnPressed, this, &Editor::applyLight);
    return page;
}

QWidget *Editor::buildCamera()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    cameraEye_ = buildFields(layout, tr("Положение камеры XYZ, м"), QStringLiteral("cameraEye"), axes);
    cameraTarget_ = buildFields(layout, tr("Точка взгляда XYZ, м"), QStringLiteral("cameraTarget"), axes);
    layout->addWidget(muted(tr("Угол обзора по вертикали %1°").arg(scene_.camera.vertical_fov)));
    auto *apply = actionButton(tr("Применить"), "applyCamera", true);
    layout->addWidget(apply);
    auto *home = actionButton(tr("Вернуть исходный ракурс"), "cameraHome");
    layout->addWidget(home);
    layout->addStretch();
    connect(apply, &QPushButton::clicked, this, &Editor::applyCamera);
    connect(home, &QPushButton::clicked, this, [this] {
        scene_.camera = camera_default();
        cameraChanged();
    });
    for (const auto &group : {cameraEye_, cameraTarget_})
        for (auto *field : group)
            connect(field, &QLineEdit::returnPressed, this, &Editor::applyCamera);
    return page;
}

void Editor::refreshObjects(int selected)
{
    const QSignalBlocker blocked(objects_);
    objects_->clear();
    for (size_t i = 0; i < scene_.object_count; ++i) {
        const Object &object = scene_.objects[i];
        objects_->addItem(tr("%1  ·  %2").arg(QString::fromWCharArray(model_names[object.model])).arg(object.id));
    }
    objects_->setCurrentRow(selected);
    refreshObjectForm();
}

void Editor::refreshLights(int selected)
{
    const QSignalBlocker blocked(lights_);
    lights_->clear();
    for (size_t i = 0; i < scene_.light_count; ++i)
        lights_->addItem(tr("Прожектор  ·  %1").arg(scene_.lights[i].id));
    lights_->setCurrentRow(selected);
    refreshLightForm();
}

void Editor::refreshObjectForm()
{
    const int row = objects_->currentRow();
    objectForm_->setVisible(row >= 0);
    removeObject_->setEnabled(row >= 0);
    if (row < 0)
        return;
    const Object &object = scene_.objects[row];
    objectName_->setText(QString::fromWCharArray(model_names[object.model]));
    showValues(objectPosition_, object.position);
    showValues(objectRotation_, object.rotation);
    showValues(objectScale_, object.scale);
    objectMaterial_->setVisible(object.editable_finish);
    finish_->setCurrentIndex(object.finish);
    objectDraft_ = object.color;
    showColor(objectColor_, objectDraft_);
}

void Editor::refreshLightForm()
{
    const int row = lights_->currentRow();
    lightForm_->setVisible(row >= 0);
    removeLight_->setEnabled(row >= 0);
    if (row < 0)
        return;
    const Spotlight &light = scene_.lights[row];
    showValues(lightPosition_, light.position);
    showValues(lightDirection_, light.direction);
    showValues(lightBeam_, vec(light.intensity, light.inner, light.outer));
    lightDraft_ = light.color;
    showColor(lightColor_, lightDraft_);
}

void Editor::refreshCamera()
{
    showValues(cameraEye_, scene_.camera.eye);
    showValues(cameraTarget_, scene_.camera.target);
}

void Editor::resetDemo()
{
    if (edited_ && QMessageBox::question(this, tr("Демо-сцена"),
                     tr("Заменить текущую сцену исходной демонстрационной композицией?"),
                     QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    const uint64_t revision = scene_.geometry_revision;
    scene_demo(&scene_);
    scene_.geometry_revision = revision + 1;
    edited_ = false;
    refreshObjects(6);
    refreshLights(0);
    refreshCamera();
    queueFrame();
}

std::optional<Vec3> Editor::readFields(const Fields &fields)
{
    QLocale locale = QLocale::c();
    locale.setNumberOptions(QLocale::RejectGroupSeparator);
    std::array<double, 3> values{};
    for (size_t i = 0; i < fields.size(); ++i) {
        bool ok = false;
        const QString text = fields[i]->text().trimmed().replace(QLatin1Char(','), QLatin1Char('.'));
        values[i] = locale.toDouble(text, &ok);
        if (!ok || !std::isfinite(values[i])) {
            fieldError(fields[i], tr("Введите конечное число. Поле: %1.").arg(fields[i]->accessibleName()));
            return std::nullopt;
        }
    }
    return vec(values[0], values[1], values[2]);
}

void Editor::fieldError(QLineEdit *field, const QString &message)
{
    setStatus(message, true);
    field->setFocus();
    field->selectAll();
}

void Editor::applyObject()
{
    const int row = objects_->currentRow();
    if (row < 0)
        return;
    const auto position = readFields(objectPosition_);
    if (!position)
        return;
    const auto rotation = readFields(objectRotation_);
    if (!rotation)
        return;
    const auto scale = readFields(objectScale_);
    if (!scale)
        return;
    const std::array components{scale->x, scale->y, scale->z};
    for (size_t i = 0; i < components.size(); ++i) {
        if (components[i] <= 0.0) {
            fieldError(objectScale_[i], tr("Масштаб по каждой оси должен быть больше нуля."));
            return;
        }
    }
    Object &previous = scene_.objects[row];
    Object next = previous;
    next.position = *position;
    next.rotation = *rotation;
    next.scale = *scale;
    if (!geometry_valid(&models_.get(), &next)) {
        fieldError(objectScale_[0], tr("Измените масштаб или положение. Вершины перестали образовывать грани."));
        return;
    }
    if (next.editable_finish) {
        next.finish = static_cast<Finish>(finish_->currentIndex());
        next.color = objectDraft_;
    }
    if (!same(previous.position, next.position) || !same(previous.rotation, next.rotation)
        || !same(previous.scale, next.scale))
        ++scene_.geometry_revision;
    previous = next;
    edited_ = true;
    queueFrame();
}

void Editor::applyLight()
{
    const int row = lights_->currentRow();
    if (row < 0)
        return;
    const auto position = readFields(lightPosition_);
    if (!position)
        return;
    const auto direction = readFields(lightDirection_);
    if (!direction)
        return;
    const auto beam = readFields(lightBeam_);
    if (!beam)
        return;
    Vec3 unit{};
    if (!unit_vector(*direction, &unit)) {
        fieldError(lightDirection_[0], tr("Ось света должна быть ненулевым вектором."));
        return;
    }
    if (beam->x < 0.0) {
        fieldError(lightBeam_[0], tr("Сила света должна быть больше или равна нулю."));
        return;
    }
    if (beam->y < 0.0 || beam->y >= beam->z || beam->z >= 90.0
        || std::cos(beam->y * DEGREES) <= std::cos(beam->z * DEGREES)) {
        fieldError(lightBeam_[1], tr("Полууглы должны удовлетворять 0° ≤ внутренний < внешний < 90°."));
        return;
    }
    Spotlight &light = scene_.lights[row];
    light = {*position, *direction, beam->x, beam->y, beam->z, lightDraft_, light.id};
    edited_ = true;
    queueFrame();
}

void Editor::applyCamera()
{
    const auto eye = readFields(cameraEye_);
    if (!eye)
        return;
    const auto target = readFields(cameraTarget_);
    if (!target)
        return;
    const Camera next{*eye, *target, scene_.camera.vertical_fov};
    if (!camera_valid(next)) {
        fieldError(cameraTarget_[0], tr("Сместите точку взгляда. Камере нужны разные точки и наклон к вертикали."));
        return;
    }
    scene_.camera = next;
    cameraChanged();
}

void Editor::chooseColor(uint32_t &draft, QPushButton *button)
{
    const QColor color = QColorDialog::getColor(QColor::fromRgb(draft), this, tr("Цвет поверхности или света"));
    if (color.isValid()) {
        draft = color.rgb() & 0x00ffffff;
        showColor(button, draft);
    }
}

void Editor::cameraChanged()
{
    edited_ = true;
    refreshCamera();
    queueFrame();
}

void Editor::selectAt(QPointF relative)
{
    if (!frame_ || frameGeneration_ != generation_)
        return;
    size_t index = 0;
    const double aspect = static_cast<double>(frame_->image.width()) / frame_->image.height();
    if (scene_pick(&models_.get(), &scene_, relative.x(), relative.y(), aspect, &index)) {
        tabs_->setCurrentIndex(0);
        objects_->setCurrentRow(static_cast<int>(index));
    }
}

void Editor::orbit(QPointF delta)
{
    const Vec3 offset = sub(orbitCamera_.eye, orbitCamera_.target);
    const double radius = std::hypot(offset.x, offset.y, offset.z);
    if (!std::isfinite(radius))
        return;
    const double horizontal = std::atan2(offset.y, offset.x) - delta.x() * 0.008;
    const double vertical = std::clamp(std::atan2(offset.z, std::hypot(offset.x, offset.y))
                                       + delta.y() * 0.008, -86 * DEGREES, 86 * DEGREES);
    const Vec3 direction = vec(std::cos(horizontal) * std::cos(vertical),
                               std::sin(horizontal) * std::cos(vertical), std::sin(vertical));
    Camera next = orbitCamera_;
    next.eye = add(next.target, mul(direction, radius));
    if (camera_valid(next)) {
        scene_.camera = next;
        cameraChanged();
    }
}

void Editor::zoom(double steps)
{
    Camera next = scene_.camera;
    const Vec3 offset = sub(next.eye, next.target);
    const double factor = std::pow(0.86, steps);
    const double radius = std::hypot(offset.x, offset.y, offset.z) * factor;
    if (!(radius >= 0.24 && radius <= 10000.0))
        return;
    next.eye = add(next.target, mul(offset, factor));
    if (camera_valid(next)) {
        scene_.camera = next;
        cameraChanged();
    }
}

void Editor::queueFrame()
{
    const auto quality = static_cast<size_t>(std::clamp(resolution_->currentIndex(), 0,
                                                       static_cast<int>(sizes.size()) - 1));
    pending_ = Request{scene_, sizes[quality], ++generation_};
    save_->setEnabled(false);
    setStatus(tr("Построение кадра…"));
    counts_->setText(tr("Предметов %1   ·   Прожекторов %2")
                     .arg(scene_.object_count).arg(scene_.light_count));
    if (running_)
        stop_.request_stop();
    else
        startFrame();
}

void Editor::startFrame()
{
    if (!pending_)
        return;
    const Request request = *pending_;
    pending_.reset();
    runningGeneration_ = request.generation;
    running_ = true;
    stop_ = std::stop_source{};
    watcher_.setFuture(QtConcurrent::run([this, request, token = stop_.get_token()] {
        if (token.stop_requested())
            return FramePtr{};
        const World *world = cache_.prepare(models_.get(), request.scene);
        return world ? renderFrame(*world, request.scene, request.size, token) : FramePtr{};
    }));
}

void Editor::acceptFrame()
{
    running_ = false;
    if (runningGeneration_ == generation_) {
        if (const FramePtr result = watcher_.result()) {
            frame_ = result;
            frameGeneration_ = runningGeneration_;
            view_->setImage(frame_->image);
            save_->setEnabled(true);
            if (frame_->coincidentLight)
                setStatus(tr("Источник совпал с точкой поверхности. Вклад в этой точке пропущен."), true);
            else
                setStatus(tr("Кадр %1 × %2   ·   %3 мс").arg(frame_->image.width())
                          .arg(frame_->image.height()).arg(frame_->milliseconds, 0, 'f', 0));
        } else {
            setStatus(tr("Не удалось построить кадр. Попробуйте уменьшить разрешение."), true);
        }
    }
    startFrame();
}

void Editor::saveFrame()
{
    if (!frame_ || frameGeneration_ != generation_)
        return;
    const FramePtr frame = frame_;
    QString path = QFileDialog::getSaveFileName(this, tr("Сохранить кадр"), tr("Сцена.png"),
                                                tr("Изображение PNG (*.png)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive))
        path += QStringLiteral(".png");
    QString error;
    if (savePng(*frame, path, &error))
        setStatus(tr("Кадр сохранён в PNG."));
    else
        setStatus(tr("Не удалось сохранить PNG. %1").arg(error), true);
}

void Editor::setStatus(const QString &message, bool warning)
{
    status_->setStyleSheet(warning ? QStringLiteral("color: #ffab9d;") : QString{});
    status_->setText(message);
}
