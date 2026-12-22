#include "mainWindow.hpp"

#include "Camera.hpp"
#include "glScene.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <type_traits>

#include <QAction>
#include <QActionGroup>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QVector3D>
#include <QWidget>
#include <QWidgetAction>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Water voxel wowow");
    m_uptime.start();

    m_scene = new GLScene(this);
    m_scene->setFocusPolicy(Qt::StrongFocus);
    m_scene->setFocus();

    buildRenderMenu();
    buildCameraMenu();
    buildGridMenu();

    buildStatusBar();

    m_scene->sendSignals();
    setCentralWidget(m_scene);
}

template<size_t N, typename Sender, typename Signal>
std::tuple<QWidget*, std::array<QDoubleSpinBox*, N>> MainWindow::buildDoubleSpinBoxRow(const std::string& text,
                                                                                       Sender* update_sender,
                                                                                       Signal update_signal,
                                                                                       QObject* update_receiver,
                                                                                       const std::function<void(uint axis, double value)>& on_interface_changed,
                                                                                       const std::function<double(double)>& update_transform,
                                                                                       QMenu* parent,
                                                                                       double single_step,
                                                                                       double range_min,
                                                                                       double range_max) {
    std::array<QDoubleSpinBox*, N> objects{};
    QWidget* widget = new QWidget(parent);
    QHBoxLayout* layout = new QHBoxLayout(widget);

    QLabel* label = new QLabel(QString::fromStdString(text), widget);
    layout->addWidget(label);

    for (size_t i = 0; i < N; i++) {
        objects[i] = new QDoubleSpinBox(widget);
        objects[i]->setRange(range_min, range_max);
        objects[i]->setSingleStep(single_step);
        if (update_receiver != nullptr && on_interface_changed != nullptr) {
            connect(objects[i], QOverload<double>::of(&QDoubleSpinBox::valueChanged), update_receiver, [on_interface_changed, i](double v) { on_interface_changed(i, v); });
        }
        layout->addWidget(objects[i]);
    }

    using VectorType = std::conditional_t<N == 1, double, std::conditional_t<N == 2, const QVector2D&, std::conditional_t<N == 3, const QVector3D&, const QVector4D>>>;
    if (update_sender != nullptr && update_signal != nullptr) {
        connect(update_sender, update_signal, widget, [objects, update_transform](VectorType v) {
            for (size_t i = 0; i < N; i++) {
                QSignalBlocker blocker(objects[i]);
                if constexpr (N == 1) {
                    objects[i]->setValue(update_transform == nullptr ? v : update_transform(v));
                } else {
                    objects[i]->setValue(update_transform == nullptr ? v[i] : update_transform(v[i]));
                }
            }
        });
    }

    auto* action = new QWidgetAction(parent);
    action->setDefaultWidget(widget);
    parent->addAction(action);
    return {widget, objects};
}
template<size_t N, typename Sender, typename Signal>
std::tuple<QWidget*, std::array<QSpinBox*, N>> MainWindow::buildSpinBoxRow(const std::string& text,
                                                                           Sender* update_sender,
                                                                           Signal update_signal,
                                                                           QObject* update_receiver,
                                                                           const std::function<void(int axis, int value)>& on_interface_changed,
                                                                           const std::function<int(int)>& update_transform,
                                                                           QMenu* parent,
                                                                           int range_min,
                                                                           int range_max) {
    std::array<QSpinBox*, N> objects{};
    QWidget* widget = new QWidget(parent);
    QHBoxLayout* layout = new QHBoxLayout(widget);

    QLabel* label = new QLabel(QString::fromStdString(text), widget);
    layout->addWidget(label);

    for (size_t i = 0; i < N; i++) {
        objects[i] = new QSpinBox(widget);
        objects[i]->setRange(range_min, range_max);
        if (update_receiver != nullptr && on_interface_changed != nullptr) {
            connect(objects[i], QOverload<int>::of(&QSpinBox::valueChanged), update_receiver, [on_interface_changed, i](int v) { on_interface_changed(i, v); });
        }
        layout->addWidget(objects[i]);
    }

    using VectorType = std::conditional_t<N == 1, int, glm::vec<N, int>>;
    if (update_sender != nullptr && update_signal != nullptr) {
        connect(update_sender, update_signal, widget, [objects, update_transform](VectorType v) {
            for (size_t i = 0; i < N; i++) {
                QSignalBlocker blocker(objects[i]);
                if constexpr (N == 1) {
                    objects[i]->setValue(update_transform == nullptr ? v : update_transform(v));
                } else {
                    objects[i]->setValue(update_transform == nullptr ? v[i] : update_transform(v[i]));
                }
            }
        });
    }

    auto* action = new QWidgetAction(parent);
    action->setDefaultWidget(widget);
    parent->addAction(action);
    return {widget, objects};
}

void MainWindow::buildRenderMenu() {
    QMenu* render_menu = menuBar()->addMenu(tr("Rendering"));

    buildSpinBoxRow<1>("Samples per pixel", m_scene, &GLScene::samplesChanged, this, [this](uint, int v) { m_scene->setSamples(v); }, nullptr, render_menu, 1, 16);

    render_menu->addSection(tr("Type"));

    QActionGroup* type_group = new QActionGroup(render_menu);
    type_group->setExclusive(true);
    std::array<QAction*, NB_DISPLAY_TYPE> type_actions{};
    for (uint i = 0; i < NB_DISPLAY_TYPE; i++) {
        type_actions[i] = new QAction(type_group);
        type_actions[i]->setCheckable(true);
        type_actions[i]->setChecked(static_cast<uint>(m_scene->getDisplayType()) == i);
        type_group->addAction(type_actions[i]);
        connect(type_actions[i], &QAction::triggered, this, [this, i]() { m_scene->setDisplayType(static_cast<DisplayType>(i)); });
        type_actions[i]->setText(tr(DISPLAY_TYPES_STR[i]));
    }
    render_menu->addActions(type_group->actions());

    QAction* grid_texture_filter = new QAction(m_scene->getLinearGridTextureSample() ? tr("Disable Linear densities (Nearest)") : tr("Enable Linear Densities"));
    connect(grid_texture_filter, &QAction::triggered, this, [this, grid_texture_filter]() {
        grid_texture_filter->setText(m_scene->toggleLinearGridTextureSample() ? tr("Disable Linear densities (Nearest)") : tr("Enable Linear Densities"));
    });
    render_menu->addAction(grid_texture_filter);

    QAction* cache_densities_to_sun = new QAction(m_scene->getDoCacheDensitiesToSun() ? tr("Disable Cache Densities To Sun") : tr("Enable Cache Densities To Sun"));
    connect(cache_densities_to_sun, &QAction::triggered, this, [this, cache_densities_to_sun]() {
        cache_densities_to_sun->setText(m_scene->toggleDoCacheDensitiesToSun() ? tr("Disable Cache Densities To Sun") : tr("Enable Cache Densities To Sun"));
    });
    render_menu->addAction(cache_densities_to_sun);

    buildSpinBoxRow<1>("Sun pos cache size", m_scene, &GLScene::densitiesToSunFactorChanged, this, [this](uint, uint v) { m_scene->setDensitiesToSunFactor(v); }, nullptr, render_menu, 1);
    
    buildDoubleSpinBoxRow<3>("Fluid Scattering Coefs", m_scene, &GLScene::scatteringCoefsChanged, this, [this](uint i, double v) { m_scene->setScatteringCoefsAxis(i, v); }, nullptr, render_menu);

    buildDoubleSpinBoxRow<3>("Sun Pos", m_scene, &GLScene::sunPosChanged, this, [this](uint i, double v) { m_scene->setSunPosAxis(i, v); }, nullptr, render_menu);
}

void MainWindow::buildCameraMenu() {
    QMenu* cam_menu = menuBar()->addMenu(tr("Camera"));

    cam_menu->addSection(tr("Type"));

    QActionGroup* type_group = new QActionGroup(cam_menu);
    type_group->setExclusive(true);
    std::array<QAction*, Camera::NB_CONTROL_TYPES> type_actions{};
    for (uint8_t i = 0; i < Camera::NB_CONTROL_TYPES; i++) {
        type_actions[i] = new QAction(type_group);
        type_actions[i]->setCheckable(true);
        type_actions[i]->setChecked(static_cast<uint8_t>(m_scene->getCamera().m_type) == i);
        type_group->addAction(type_actions[i]);
        connect(type_actions[i], &QAction::triggered, this, [this, i]() { m_scene->setCamType(static_cast<Camera::ControlType>(i)); });
        type_actions[i]->setText(tr(Camera::CONTROL_TYPES_STR[i]));
    }
    cam_menu->addActions(type_group->actions());

    QAction* cycle = new QAction(tr("Cycle type"));
    cycle->setShortcut(QKeySequence(Qt::Key_C));
    connect(cycle, &QAction::triggered, m_scene, &GLScene::cycleCamType);
    cam_menu->addAction(cycle);

    auto [pw, _] = buildDoubleSpinBoxRow<3>("Position", m_scene, &GLScene::camPosChanged, this, [this](uint i, double v) { m_scene->setCamPosAxis(i, v); }, nullptr, cam_menu);
    QWidget* position_widget = pw;

    buildDoubleSpinBoxRow<
        1>("Fov", m_scene, &GLScene::camFovyChanged, this, [this](uint, double v) { m_scene->setCamFovy(glm::radians(v)); }, [](double rad) { return glm::degrees(rad); }, cam_menu, 0.1, 0.1, 179.9);

    cam_menu->addSection(tr("Near/Far"));
    // TODO:

    cam_menu->addSection(tr("Rotation Speed"));
    // TODO:

    cam_menu->addSection(tr("Distance To Center"));
    // TODO:

    cam_menu->addSection(tr("Zoom Rate"));
    // TODO:

    cam_menu->addSection(tr("Zoom Range"));
    // TODO:

    cam_menu->addSection(tr("Elasticity"));
    // TODO:

    // enable / disable things depending on the type
    connect(m_scene, &GLScene::camTypeChanged, this, [type_actions, position_widget](Camera::ControlType type) {
        position_widget->setDisabled(type != Camera::ControlType::FreeCam);
        for (uint8_t i = 0; i < Camera::NB_CONTROL_TYPES; i++) {
            type_actions[i]->blockSignals(true);
            type_actions[i]->setChecked(i == static_cast<uint8_t>(type));
            type_actions[i]->blockSignals(false);
        }
    });
}

void MainWindow::buildGridMenu() {
    QMenu* grid_menu = menuBar()->addMenu(tr("Grid"));

    grid_menu->addSection(tr("Size"));

    auto [size_coords_widget, sa] = buildSpinBoxRow<3>("Grid size", m_scene, &GLScene::gridSizeChanged, nullptr, nullptr, nullptr, grid_menu, 1);
    std::array<QSpinBox*, 3> size_axis{sa};

    QWidget* reset_grid_widget = new QWidget(grid_menu);
    QFormLayout* reset_grid_layout = new QFormLayout(reset_grid_widget);
    QPushButton* reset_grid_button = new QPushButton("Reset Grid");
    connect(reset_grid_button, &QPushButton::pressed, this, [this, size_axis]() { this->m_scene->setGridsize(size_axis[0]->value(), size_axis[1]->value(), size_axis[2]->value()); });
    reset_grid_layout->addRow(tr("Reset Grid:"), reset_grid_button);
    auto* reset_grid_action = new QWidgetAction(grid_menu);
    reset_grid_action->setDefaultWidget(reset_grid_widget);
    grid_menu->addAction(reset_grid_action);

    // TODO: start pattern

    grid_menu->addSection(tr("Simulation"));

    // TODO: viscosity, etc...

    QAction* update_loop_button = new QAction(m_scene->getUpdateLoopEnabled() ? tr("Disable update loop") : tr("Enable update loop"));
    connect(update_loop_button, &QAction::triggered, this, [this, update_loop_button]() {
        update_loop_button->setText(m_scene->toggleUpdateLoop() ? tr("Disable update loop") : tr("Enable update loop"));
    });
    grid_menu->addAction(update_loop_button);

    buildDoubleSpinBoxRow<1>("Custom delta time", m_scene, &GLScene::customDeltaTimeChanged, this, [this](uint, double v) { m_scene->setCustomDeltaTime(v); }, nullptr, grid_menu, 0.1, 0.);

    QAction* update_loop_use_custom_delta_time_button = new QAction(m_scene->getUseCustomDeltaTime() ? tr("Use real delta time") : tr("Use custom delta time"));
    connect(update_loop_use_custom_delta_time_button, &QAction::triggered, this, [this, update_loop_use_custom_delta_time_button]() {
        update_loop_use_custom_delta_time_button->setText(m_scene->toggleUseCustomDeltaTime() ? tr("Use real delta time") : tr("Use custom delta time"));
    });
    grid_menu->addAction(update_loop_use_custom_delta_time_button);

    QAction* step_button = new QAction(tr("Step"));
    step_button->setShortcut(QKeySequence(Qt::Key_P));
    connect(step_button, &QAction::triggered, m_scene, [this]() { m_scene->updateGrid(); });
    grid_menu->addAction(step_button);
}

void MainWindow::buildStatusBar() {
    std::filesystem::path perf_dir_path = std::filesystem::current_path();
    perf_dir_path.append("logs/perfs/");
    std::filesystem::create_directories(perf_dir_path);

    QStatusBar* status_bar = statusBar();

    std::filesystem::path update_time_path = perf_dir_path;
    update_time_path.append(QDateTime::currentDateTime().toString("yy_MM_dd-HH_mm_ss").toStdString() + "_update.log");
    m_update_log = std::ofstream(update_time_path);
    if (m_update_log.is_open()) {
        m_update_log << "time,update_time_ms,screen_size_x,screen_size_y,samples,display_type,grid_size_x,grid_size_y,grid_size_z" << std::endl;
    }
    QLabel* update_label = new QLabel(status_bar);
    status_bar->addWidget(update_label);
    connect(m_scene, &GLScene::objectUpdatedNs, this, [this, update_label](uint64_t _update_time_ns) {
        float ms_time = static_cast<float>(_update_time_ns) * 1.e-6;
        update_label->setText(QString("Update Time: ") + QString().setNum(ms_time, 'f', 2) + QString("ms"));

        if (m_update_log.is_open()) {
            m_update_log << getUpTimeSec() << "," << ms_time << "," //
                         << m_scene->size().width() << "," << m_scene->size().height() << "," << m_scene->getSamples() << "," << displayTypeToString(m_scene->getDisplayType()) << ","
                         << m_scene->getGrid().getSize().x << "," << m_scene->getGrid().getSize().y << "," << m_scene->getGrid().getSize().z << std::endl;
        }
    });

    std::filesystem::path frame_time_path = perf_dir_path;
    frame_time_path.append(QDateTime::currentDateTime().toString("yy_MM_dd-HH_mm_ss").toStdString() + "_frame.log");
    m_frame_log = std::ofstream(frame_time_path);
    if (m_frame_log.is_open()) {
        m_frame_log << "time,frame_time_ms,screen_size_x,screen_size_y,samples,display_type,grid_size_x,grid_size_y,grid_size_z" << std::endl;
    }
    QLabel* frame_label = new QLabel(status_bar);
    status_bar->addWidget(frame_label);
    connect(m_scene, &GLScene::frameSwappedNs, this, [this, frame_label](uint64_t _frame_time_ns) {
        float ms_time = static_cast<float>(_frame_time_ns) * 1.e-6;
        frame_label->setText(QString("Frame Time: ") + QString().setNum(ms_time, 'f', 2) + QString("ms"));

        if (m_frame_log.is_open()) {
            m_frame_log << getUpTimeSec() << "," << ms_time << "," //
                        << m_scene->size().width() << "," << m_scene->size().height() << "," << m_scene->getSamples() << "," << displayTypeToString(m_scene->getDisplayType()) << ","
                        << m_scene->getGrid().getSize().x << "," << m_scene->getGrid().getSize().y << "," << m_scene->getGrid().getSize().z << std::endl;
        }
    });
}