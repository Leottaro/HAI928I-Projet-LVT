#pragma once

#include "Camera.hpp"
#include "FluidGrid.hpp"
#include "ParticleFluidGrid.hpp"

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

enum class DisplayType : uint { AIP, MIP, TotalDensity, Volumetric, SurfaceNormal, TotalDensitySurface, VolumetricSurface, __COUNT };
inline static constexpr uint NB_DISPLAY_TYPE{static_cast<uint>(DisplayType::__COUNT)};
inline static constexpr std::array<const char*, NB_DISPLAY_TYPE> DISPLAY_TYPES_STR{"AIP", "MIP", "TotalDensity", "Volumetric", "SurfaceNormal", "TotalDensitySurface", "VolumetricSurface"};
inline static constexpr const char* displayTypeToString(DisplayType _type) {
    return DISPLAY_TYPES_STR[static_cast<uint>(_type)];
}

class GLScene : public QOpenGLWidget,
                protected QOpenGLExtraFunctions {
    Q_OBJECT

private:
    bool m_core{false};
    QMetaObject::Connection m_cleanup_connection;

    bool m_update_loop_enabled{false};
    bool m_use_custom_delta_time{true};
    float m_custom_delta_time{1.f / 60.f};
    QTimer m_update_timer;
    QElapsedTimer m_update_clock;

    qint64 m_last_frame_swap_ns, m_last_frame_object_swap_ns;
    QElapsedTimer m_frame_clock;

    QPointF m_last_mouse_pos;
    bool m_has_last_mouse_pos{false};
    QSet<int> m_pressed_keys;

    std::unique_ptr<QOpenGLShaderProgram> m_compute_cache_program, m_compute_program, m_display_program;
    size_t m_vertex_shader_hash, m_fragment_shader_hash, m_compute_shader_hash;
    QOpenGLVertexArrayObject m_vao;

    uint m_temporal_filter_size{4u}; // https://alain.xyz/blog/ray-tracing-filtering
    uint m_frame_count{0u};

    DisplayType m_display_type{DisplayType::Volumetric};
    bool m_linear_grid_texture_sample{true};
    bool m_do_cache_densities_to_sun{true};
    uint m_densities_to_sun_factor{4};
    QVector3D m_scattering_coefs{10., 8., 3.};
    QVector3D m_sun_pos{0., 1.2, 0.};

    Camera m_camera;
    std::unique_ptr<FluidGrid> m_grid{new ParticleFluidGrid(glm::uvec3(32, 32, 32))};
    QOpenGLTexture* m_output_texture;
    QOpenGLTexture* m_grid_densities_texture;
    QOpenGLTexture* m_grid_fluids_texture;
    QOpenGLTexture* m_densities_to_sun_texture;
    bool m_grid_updated{true};

public:
    explicit GLScene(QWidget* parent = nullptr);
    ~GLScene() override;

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

    uint getTemporalFilterSize() { return m_temporal_filter_size; }
    DisplayType getDisplayType() { return m_display_type; }
    bool getLinearGridTextureSample() const { return m_linear_grid_texture_sample; }
    bool getDoCacheDensitiesToSun() const { return m_do_cache_densities_to_sun; }
    uint getDensitiesToSunFactor() const { return m_densities_to_sun_factor; }
    const QVector3D& getSunPos() const { return m_sun_pos; }
    const QVector3D& getScatteringCoefs() const { return m_scattering_coefs; }

    const Camera& getCamera() const { return m_camera; }

    const FluidGrid* getGrid() const { return m_grid.get(); }
    bool getUpdateLoopEnabled() const { return m_update_loop_enabled; }
    bool getUseCustomDeltaTime() const { return m_update_loop_enabled; }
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
    void setGridTextureFilter();
    void recreateGridTexture();
    void recreateOutputTexture(int w, int h);
    void passUniforms(QOpenGLExtraFunctions* f, QOpenGLShaderProgram* program);

public slots:
    void updateObjects();
    void updateGrid(float _delta_time);
    void updateGrid() { updateGrid(m_custom_delta_time); }
    void recompileShaders();
    void sendSignals() const;

    void setTemporalFilterSize(int _size);
    void setDisplayType(DisplayType _type);
    void setLinearGridTextureSample(bool _enabled);
    bool toggleLinearGridTextureSample() {
        setLinearGridTextureSample(!m_linear_grid_texture_sample);
        return m_linear_grid_texture_sample;
    }
    void setDoCacheDensitiesToSun(bool _enabled);
    bool toggleDoCacheDensitiesToSun() {
        setDoCacheDensitiesToSun(!m_do_cache_densities_to_sun);
        return m_do_cache_densities_to_sun;
    }
    void setDensitiesToSunFactor(uint _densities_to_sun_factor);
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
    void setUseCustomDeltaTime(bool _enabled);
    bool toggleUseCustomDeltaTime() {
        setUseCustomDeltaTime(!m_use_custom_delta_time);
        return m_use_custom_delta_time;
    }
    void setCustomDeltaTime(float _delta_time);

signals:
    void objectUpdatedNs(uint64_t _update_time_ns) const;
    void frameSwappedNs(uint64_t _frame_time_ns) const;

    void temporalFilterSizeChanged(int _size) const;
    void displayTypeChanged(DisplayType _type) const;
    void doCacheDensitiesToSunChanged(bool _enable) const;
    void densitiesToSunFactorChanged(uint _densities_to_sun_factor) const;
    void linearGridTextureSampleChanged(bool _do_linear) const;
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
    void useCustomDeltaTimeChanged(bool _enabled) const;
    void customDeltaTimeChanged(float _delta_time) const;
};