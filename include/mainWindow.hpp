#pragma once

#include "glScene.hpp"

#include <limits>
#include <fstream>
#include <qelapsedtimer.h>

#include <QDoubleSpinBox>
#include <QMainWindow>
#include <QSpinBox>

class MainWindow : public QMainWindow {
    Q_OBJECT

private:
    GLScene* m_scene;

    QElapsedTimer m_uptime;
    std::ofstream m_update_log;
    std::ofstream m_frame_log;

public:
    MainWindow(QWidget* parent = nullptr);

private:
    template<size_t N, typename Sender, typename Signal>
    std::tuple<QWidget*, std::array<QDoubleSpinBox*, N>> buildDoubleSpinBoxRow(const std::string& text,
                                                                               Sender* update_sender,
                                                                               Signal update_signal,
                                                                               QObject* update_receiver,
                                                                               const std::function<void(uint axis, double value)>& on_interface_changed,
                                                                               const std::function<double(double)>& update_transform,
                                                                               QMenu* parent,
                                                                               double single_step = 1.e-2,
                                                                               double range_min = -std::numeric_limits<double>::max(),
                                                                               double range_max = std::numeric_limits<double>::max());
    template<size_t N, typename Sender, typename Signal>
    std::tuple<QWidget*, std::array<QSpinBox*, N>> buildSpinBoxRow(const std::string& text,
                                                                   Sender* update_sender,
                                                                   Signal update_signal,
                                                                   QObject* update_receiver,
                                                                   const std::function<void(int axis, int value)>& on_interface_changed,
                                                                   const std::function<int(int)>& update_transform,
                                                                   QMenu* parent,
                                                                   int range_min = std::numeric_limits<int>::min(),
                                                                   int range_max = std::numeric_limits<int>::max());

    float getUpTimeSec() const { return static_cast<float>(m_uptime.nsecsElapsed()) * 1.e-9f; }

    void buildRenderMenu();
    void buildCameraMenu();
    void buildGridMenu();
    
    void buildStatusBar();
};