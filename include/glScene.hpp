#pragma once

#include "Camera.hpp"
#include "Grid.hpp"

#include <cstdint>
#include <memory>

#include <QElapsedTimer>
#include <QEvent>
#include <QKeyEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QOpenGLExtraFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLWidget>
#include <QTimer>
#include <QVector2D>
#include <QVector3D>
#include <QWheelEvent>
#include <QWidget>

enum class DisplayType : uint { AIP, MIP, TotalDensity, Volumetric, __COUNT };
inline static constexpr uint NB_DISPLAY_TYPE{static_cast<uint>(DisplayType::__COUNT)};
inline static constexpr std::array<const char*, NB_DISPLAY_TYPE> DISPLAY_TYPES_STR{"AIP", "MIP", "TotalDensity", "Volumetric"};
inline static constexpr const char * displayTypeToString(DisplayType _type) { return DISPLAY_TYPES_STR[static_cast<uint>(_type)]; }

class GLScene : public QOpenGLWidget,
                protected QOpenGLExtraFunctions {
    Q_OBJECT

private:
    bool m_core{false};
    QMetaObject::Connection m_cleanup_connection;

    bool m_update_loop_enabled{false};
    float m_custom_delta_time{1.e-2f};
    QTimer m_update_timer;
    QElapsedTimer m_update_clock;
    uint64_t m_update_time_ns;
    uint64_t m_frame_time_ns;

    QPointF m_last_mouse_pos;
    bool m_has_last_mouse_pos{false};
    QSet<int> m_pressed_keys;

    std::unique_ptr<QOpenGLShaderProgram> m_compute_program;
    std::unique_ptr<QOpenGLShaderProgram> m_display_program;
    QOpenGLVertexArrayObject m_vao;

    uint m_samples{1u};
    DisplayType m_display_type{DisplayType::Volumetric};
    QVector3D m_scattering_coefs{10., 8., 3.};
    QVector3D m_sun_pos{0., 1.2, 0.};

    Camera m_camera;
    EulerianFluidGrid m_grid{
        {64, 64, 64}
    };
    QOpenGLTexture* m_grid_densities_texture;
    QOpenGLTexture* m_output_texture;
    bool m_grid_updated{true};

public:
    explicit GLScene(QWidget* parent = nullptr);
    ~GLScene() override;

    float getUpdateElapsedTimeSec() const { return static_cast<float>(m_update_time_ns) * 1e-9f; }
    float getFrameElapsedTimeSec() const { return static_cast<float>(m_frame_time_ns) * 1e-9f; }
    float getUpdateElapsedTimeMs() const { return static_cast<float>(m_update_time_ns) * 1e-6f; }
    float getFrameElapsedTimeMs() const { return static_cast<float>(m_frame_time_ns) * 1e-6f; }

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

    uint getSamples() { return m_samples; }
    DisplayType getDisplayType() { return m_display_type; }
    const QVector3D& getSunPos() const { return m_sun_pos; }
    const QVector3D& getScatteringCoefs() const { return m_scattering_coefs; }

    const Camera& getCamera() const { return m_camera; }

    const EulerianFluidGrid& getGrid() const { return m_grid; }
    bool getUpdateLoopEnabled() const { return m_update_loop_enabled; }
    float getCustomDeltaTime() const { return m_custom_delta_time; }

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int width, int height) override;

    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void cleanupGL();
    void uploadGridTexture();
    void recreateGridTexture();
    void recreateOutputTexture(int w, int h);

public slots:
    void updateObjects();
    bool recompileShaders();
    void sendSignals() const;

    void setSamples(int _samples);
    void setDisplayType(DisplayType _type);
    void setScatteringCoefs(const QVector3D& _scattering_coefs);
    void setScatteringCoefsAxis(uint8_t axis, double v);
    void setSunPos(const QVector3D& _sun_pos);
    void setSunPosAxis(uint8_t axis, double v);

    void setCamType(Camera::ControlType _type);
    void cycleCamType();
    void setCamPos(const QVector3D& _cam_pos);
    void setCamPosAxis(uint8_t axis, double v);
    void setCamFovy(float _fovy);
    void setCamNearFar(const QVector2D& _near_far);
    void setCamRotationSpeed(float _rotation_speed);
    void setCamFreeCamSpeed(float _free_cam_speed);
    void setCamDistanceToCenter(float _distance_to_center);
    void setCamZoomRate(float _zoom_rate);
    void setCamZoomRange(const QVector2D& _zoom_range);
    void setCamElasticity(float _elasticity);

    void setGridsize(uint x, uint y, uint z);
    void setUpdateLoopEnabled(bool _enabled);
    bool toggleUpdateLoop() {
        setUpdateLoopEnabled(!m_update_loop_enabled);
        return m_update_loop_enabled;
    }
    void setCustomDeltaTime(float _delta_time);

signals:
    void samplesChanged(int _samples) const;
    void displayTypeChanged(DisplayType _type) const;
    void scatteringCoefsChanged(const QVector3D& _scattering_coefs) const;
    void sunPosChanged(const QVector3D& _sun_pos) const;

    void camTypeChanged(Camera::ControlType _type) const;
    void camPosChanged(const QVector3D& _cam_pos) const;
    void camFovyChanged(float _fovy) const;
    void camNearFarChanged(const QVector2D& _near_far) const;
    void camRotationSpeedChanged(float _rotation_speed) const;
    void camFreeSpeedChanged(float _free_cam_speed) const;
    void camDistanceToCenterChanged(float _distance_to_center) const;
    void camZoomRateChanged(float _zoom_rate) const;
    void camZoomRangeChanged(const QVector2D& _zoom_range) const;
    void camElasticityChanged(float _elasticity) const;

    void gridSizeChanged(const glm::uvec3&) const;
    void updateLoopEnabledChanged(bool _enabled) const;
    void customDeltaTimeChanged(float _delta_time) const;
};