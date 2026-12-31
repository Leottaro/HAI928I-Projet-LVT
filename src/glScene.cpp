#include "glScene.hpp"

#include "EulerianFluidGrid.hpp"

#include <iostream>
#include <string>

#include <QElapsedTimer>
#include <QFile>
#include <QOpenGLContext>
#include <QOpenGLPixelTransferOptions>
#include <QOpenGLTexture>
#include <QVector3D>

constexpr const char *COMPUTE_SHADER_FILE = "./shaders/ray_traversal.comp";
constexpr const char *VERTEX_SHADER_FILE = "./shaders/viewport.vert";
constexpr const char *FRAGMENT_SHADER_FILE = "./shaders/viewport_texture.frag";

QVector3D glm_to_QVector(const glm::vec3 &p_vector) {
    return QVector3D(p_vector.x, p_vector.y, p_vector.z);
}

GLScene::GLScene(QWidget *parent) : QOpenGLWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);

    m_core = QSurfaceFormat::defaultFormat().profile() == QSurfaceFormat::CoreProfile;

    m_frame_clock.start();
    connect(this, &GLScene::frameSwapped, this, [this]() {
        // ça marche car on est sur plusieurs threads
        const qint64 now = m_frame_clock.nsecsElapsed();
        const qint64 elapsed = now - m_last_frame_swap_ns;
        m_last_frame_swap_ns = now;
        emit frameSwappedNs(elapsed - m_last_frame_object_swap_ns);

        m_grid_updated = false;
        m_frame_count++;

        update();
    });

    // TODO: update thread ?
    m_update_timer.setInterval(0);
    m_update_timer.setTimerType(Qt::PreciseTimer);
    m_update_timer.setSingleShot(false);
    connect(&m_update_timer, &QTimer::timeout, this, &GLScene::updateObjects);
    m_update_timer.start();
    m_update_clock.restart();
}

GLScene::~GLScene() {
    disconnect(m_cleanup_connection);
    cleanupGL();
}

QSize GLScene::minimumSizeHint() const {
    return QSize(50, 50);
}

QSize GLScene::sizeHint() const {
    return QSize(1280, 720);
}

void GLScene::updateObjects() {
    QElapsedTimer update_timer;
    update_timer.start();

    const float real_delta_time = static_cast<float>(m_update_clock.nsecsElapsed()) * 1.e-9f;
    m_update_clock.restart();

    if (m_camera.m_type == Camera::ControlType::FreeCam) {
        m_camera.onKeysHeld(m_pressed_keys, real_delta_time);
        emit camPosChanged(m_camera.m_cam_pos);
    }

    if (m_pressed_keys.contains(Qt::Key::Key_R)) {
        makeCurrent();
        recompileShaders();
        doneCurrent();
    }
    if (m_update_loop_enabled) {
        updateGrid(m_use_custom_delta_time ? m_custom_delta_time : real_delta_time);
    }

    m_last_frame_object_swap_ns = update_timer.nsecsElapsed();
    emit objectUpdatedNs(m_last_frame_object_swap_ns);
}

void GLScene::updateGrid(float _delta_time) {
    m_grid->update(_delta_time);
    m_grid_updated = true;
    update();
}

void GLScene::initializeGL() {
    QOpenGLExtraFunctions *f = QOpenGLContext::currentContext()->extraFunctions();

    m_cleanup_connection = connect(QOpenGLContext::currentContext(), &QOpenGLContext::aboutToBeDestroyed, this, &GLScene::cleanupGL);

    f->initializeOpenGLFunctions();
    f->glClearColor(0, 0, 0, 1);

    m_vao.create();

    recompileShaders();

    m_output_texture = new QOpenGLTexture(QOpenGLTexture::Target2DArray);
    m_grid_densities_texture = new QOpenGLTexture(QOpenGLTexture::Target3D);
    m_grid_fluids_texture = new QOpenGLTexture(QOpenGLTexture::Target3D);
    m_densities_to_sun_texture = new QOpenGLTexture(QOpenGLTexture::Target3D);

    setGridsize(m_grid->getSize().x, m_grid->getSize().y, m_grid->getSize().z);
    resizeGL(size().width(), size().height());
}

void GLScene::uploadGridTexture() {
    if (!m_grid_densities_texture->isCreated() || !m_grid_fluids_texture->isCreated()) {
        recreateGridTexture();
    }

    m_grid_densities_texture->setData(QOpenGLTexture::PixelFormat::Red, QOpenGLTexture::PixelType::Float32, m_grid->getDensityGrid().getDataVector().data());

    QOpenGLPixelTransferOptions options;
    options.setAlignment(1);
    m_grid_fluids_texture->setData(QOpenGLTexture::Red_Integer, QOpenGLTexture::UInt8, m_grid->getStateGrid().getDataVector().data(), &options);
}

void GLScene::setGridTextureFilter() {
    makeCurrent();

    QOpenGLTexture::Filter filter = m_linear_grid_texture_sample ? QOpenGLTexture::Filter::Linear : QOpenGLTexture::Filter::Nearest;
    m_grid_densities_texture->setMinMagFilters(filter, filter);
    m_grid_densities_texture->setBorderColor(0, 0, 0, 1);
    m_grid_densities_texture->setWrapMode(QOpenGLTexture::WrapMode::ClampToEdge);

    m_grid_fluids_texture->setMinMagFilters(QOpenGLTexture::Filter::Nearest, QOpenGLTexture::Filter::Nearest);
    m_grid_fluids_texture->setBorderColor(1, 1, 1, 1);
    m_grid_fluids_texture->setWrapMode(QOpenGLTexture::WrapMode::ClampToBorder);

    m_densities_to_sun_texture->setMinMagFilters(QOpenGLTexture::Filter::Linear, QOpenGLTexture::Filter::Linear);
    m_densities_to_sun_texture->setBorderColor(0, 0, 0, 1);
    m_densities_to_sun_texture->setWrapMode(QOpenGLTexture::WrapMode::ClampToEdge);

    doneCurrent();
}

void GLScene::recreateGridTexture() {
    if (m_grid_densities_texture->isCreated())
        m_grid_densities_texture->destroy();
    m_grid_densities_texture->create();
    m_grid_densities_texture->setFormat(QOpenGLTexture::TextureFormat::R32F);
    m_grid_densities_texture->setSize(m_grid->getSize().x, m_grid->getSize().y, m_grid->getSize().z);
    m_grid_densities_texture->setMipLevels(1);
    m_grid_densities_texture->allocateStorage();

    if (m_grid_fluids_texture->isCreated())
        m_grid_fluids_texture->destroy();
    m_grid_fluids_texture->create();
    m_grid_fluids_texture->setFormat(QOpenGLTexture::TextureFormat::R8U);
    m_grid_fluids_texture->setSize(m_grid->getSize().x, m_grid->getSize().y, m_grid->getSize().z);
    m_grid_fluids_texture->setMipLevels(1);
    m_grid_fluids_texture->allocateStorage();

    if (m_densities_to_sun_texture->isCreated())
        m_densities_to_sun_texture->destroy();
    m_densities_to_sun_texture->create();
    m_densities_to_sun_texture->setFormat(QOpenGLTexture::TextureFormat::R16F);
    m_densities_to_sun_texture->setSize(m_grid->getSize().x * m_densities_to_sun_factor + 1, m_grid->getSize().y * m_densities_to_sun_factor + 1, m_grid->getSize().z * m_densities_to_sun_factor + 1);
    m_densities_to_sun_texture->setMipLevels(1);
    m_densities_to_sun_texture->allocateStorage();

    setGridTextureFilter();
    uploadGridTexture();
}

void GLScene::recreateOutputTexture(int w, int h) {
    if (m_output_texture->isCreated())
        m_output_texture->destroy();

    m_output_texture->create();
    m_output_texture->setFormat(QOpenGLTexture::TextureFormat::RGBA8_UNorm);
    m_output_texture->setSize(w, h);
    m_output_texture->setLayers(m_temporal_filter_size);
    m_output_texture->setMipLevels(1);
    m_output_texture->allocateStorage();

    m_output_texture->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
    m_output_texture->setWrapMode(QOpenGLTexture::ClampToEdge);
}

void GLScene::passUniforms(QOpenGLExtraFunctions *f, QOpenGLShaderProgram *program) {
    f->glBindImageTexture(0, m_output_texture->textureId(), 0, GL_FALSE, m_frame_count % m_temporal_filter_size, GL_WRITE_ONLY, GL_RGBA8);
    f->glUniform1ui(program->uniformLocation("temporal_filter_size"), m_temporal_filter_size);
    f->glUniform1ui(program->uniformLocation("frame_count"), m_frame_count);
    program->setUniformValue("scattering_coefs", m_scattering_coefs);
    program->setUniformValue("sun_pos", m_sun_pos);

    program->setUniformValue("near_plane", m_camera.m_near_far.x());
    program->setUniformValue("cam_pos", m_camera.getCamPos());
    program->setUniformValue("inv_viewproj", (m_camera.getProjection() * m_camera.getView()).inverted());
    program->setUniformValue("inv_screen", QVector2D{static_cast<float>(1. / size().width()), static_cast<float>(1. / size().height())});

    m_grid_densities_texture->bind(1);
    m_grid_fluids_texture->bind(2);
    f->glUniform3ui(program->uniformLocation("grid_size"), m_grid->getSize()[0], m_grid->getSize()[1], m_grid->getSize()[2]);
    program->setUniformValue("inv_grid_size", glm_to_QVector(1.f / glm::vec3(m_grid->getSize())));
    program->setUniformValue("grid_pos", glm_to_QVector(m_grid->getWorldPos()));
    program->setUniformValue("grid_max", glm_to_QVector(m_grid->getWorldPos() + glm::vec3(m_grid->getSize()) * m_grid->getWorldCellSize()));
    program->setUniformValue("grid_pos_safe", glm_to_QVector(m_grid->getWorldPos() + glm::vec3(1.e-2f)));
    program->setUniformValue("grid_max_safe", glm_to_QVector(m_grid->getWorldPos() + glm::vec3(m_grid->getSize()) * m_grid->getWorldCellSize() - glm::vec3(1.e-2f)));
    program->setUniformValue("grid_cell_dims", glm_to_QVector(m_grid->getWorldCellSize()));
    program->setUniformValue("inv_grid_cell_dims", glm_to_QVector(1.f / m_grid->getWorldCellSize()));

    f->glUniform1ui(program->uniformLocation("do_cache_densities_to_sun"), static_cast<uint>(m_do_cache_densities_to_sun));
    f->glUniform1ui(program->uniformLocation("densities_to_sun_factor"), m_densities_to_sun_factor);
    program->setUniformValue("inv_densities_to_sun_factor", 1.f / static_cast<float>(m_densities_to_sun_factor));
    program->setUniformValue("inv_densities_to_sun_size", glm_to_QVector(1.f / static_cast<glm::vec3>(m_grid->getSize() * static_cast<uint>(m_densities_to_sun_factor) + 1u)));
}

void GLScene::paintGL() {
    QOpenGLExtraFunctions *f = QOpenGLContext::currentContext()->extraFunctions();
    f->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (!m_display_program->isLinked() || !m_compute_cache_program->isLinked() || !m_compute_program->isLinked()) {
        return;
    }

    if (m_grid_updated) {
        uploadGridTexture();
    }

    if (m_grid_updated && m_do_cache_densities_to_sun && (m_display_type == DisplayType::Volumetric || m_display_type == DisplayType::VolumetricSurface)) {
        m_compute_cache_program->bind();

        passUniforms(f, m_compute_cache_program.get());

        f->glBindImageTexture(3, m_densities_to_sun_texture->textureId(), 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_R16F);
        f->glDispatchCompute((m_grid->getSize().x * m_densities_to_sun_factor + 1 + 7) / 8,
                             (m_grid->getSize().y * m_densities_to_sun_factor + 1 + 7) / 8,
                             (m_grid->getSize().z * m_densities_to_sun_factor + 1 + 7) / 8);
        f->glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);

        m_compute_cache_program->release();
    }

    m_compute_program->bind();

    passUniforms(f, m_compute_program.get());

    m_densities_to_sun_texture->bind(3);
    f->glDispatchCompute((m_output_texture->width() + 15) / 16, (m_output_texture->height() + 15) / 16, 1);
    f->glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);

    m_compute_program->release();

    // Frag + Vert - display the texture
    m_display_program->bind();
    QOpenGLVertexArrayObject::Binder vao(&m_vao);
    m_output_texture->bind(0);
    f->glUniform1ui(m_display_program->uniformLocation("temporal_filter_size"), m_temporal_filter_size);
    f->glUniform1ui(m_display_program->uniformLocation("frame_count"), m_frame_count);
    f->glUniform1ui(m_display_program->uniformLocation("texture_i"), m_frame_count % m_temporal_filter_size);
    f->glDrawArrays(GL_TRIANGLES, 0, 3);
    m_display_program->release();
}

void GLScene::resizeGL(int w, int h) {
    m_camera.setAspectRatio(h > 0 ? static_cast<float>(w) / h : 1.f);
    makeCurrent();
    recreateOutputTexture(w, h);
    doneCurrent();
}

void GLScene::cleanupGL() {
    makeCurrent();
    m_compute_program.reset(nullptr);
    m_display_program.reset(nullptr);
    m_output_texture->destroy();
    m_grid_densities_texture->destroy();
    m_grid_fluids_texture->destroy();
    m_densities_to_sun_texture->destroy();
    m_vao.destroy();
    doneCurrent();
}

void GLScene::recompileShaders() {
    std::hash<std::string> shader_hasher;

    QFile vertex_shader_file(VERTEX_SHADER_FILE);
    QFile fragment_shader_file(FRAGMENT_SHADER_FILE);
    if (!vertex_shader_file.open(QIODevice::ReadOnly) || !fragment_shader_file.open(QIODevice::ReadOnly)) {
        std::cerr << "Error GLScene::recompileShaders : couldn't open " << VERTEX_SHADER_FILE << std::endl;
    } else {
        std::string vertex_shader_source = vertex_shader_file.readAll().toStdString();
        std::string fragment_shader_source = fragment_shader_file.readAll().toStdString();
        size_t vertex_hash = shader_hasher(vertex_shader_source);
        size_t fragment_hash = shader_hasher(fragment_shader_source);

        if (m_vertex_shader_hash != vertex_hash || m_fragment_shader_hash != fragment_hash) {
            m_vertex_shader_hash = vertex_hash;
            m_fragment_shader_hash = fragment_hash;
            std::cout << "Compiling m_display_program..." << std::endl;
            m_display_program.reset(new QOpenGLShaderProgram());
            if (!m_display_program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertex_shader_source.data()) ||
                !m_display_program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment_shader_source.data()) || !m_display_program->link() || !m_display_program->bind()) {
                std::cerr << "Error GLScene::recompileShaders : couldn't compile or link vertex or fragment shader : \n" << m_compute_program->log().toStdString() << std::endl;
            } else {
                std::cout << "m_display_program compiled !" << std::endl;
                m_display_program->release();
            }
        }
    }

    QFile compute_shader_file(COMPUTE_SHADER_FILE);
    if (!compute_shader_file.open(QIODevice::ReadOnly)) {
        std::cerr << "Error GLScene::recompileShaders : couldn't open " << COMPUTE_SHADER_FILE << std::endl;
    } else {
        std::string compute_shader_source = compute_shader_file.readAll().toStdString();

        const int version_end = std::max(-1, static_cast<int>(compute_shader_source.find('\n', compute_shader_source.find("#version"))));
        compute_shader_source.insert(version_end + 1, "#define RENDERING_TYPE " + std::to_string(static_cast<uint>(m_display_type)) + '\n');

        size_t compute_hash = shader_hasher(compute_shader_source);
        if (m_compute_shader_hash != compute_hash) {
            m_compute_shader_hash = compute_hash;

            std::cout << "Compiling m_compute_program..." << std::endl;
            m_compute_program.reset(new QOpenGLShaderProgram());
            if (!m_compute_program->addShaderFromSourceCode(QOpenGLShader::Compute, compute_shader_source.data()) || !m_compute_program->link() || !m_compute_program->bind()) {
                std::cerr << "Error GLScene::recompileShaders : couldn't compile or link compute shader : \n" << m_compute_program->log().toStdString() << std::endl;
            } else {
                std::cout << "m_compute_program compiled !" << std::endl;
                m_compute_program->release();
            }

            std::cout << "Compiling m_compute_cache_program..." << std::endl;
            compute_shader_source.insert(version_end + 1, "#define IS_CACHE_PASS\n");
            m_compute_cache_program.reset(new QOpenGLShaderProgram());
            if (!m_compute_cache_program->addShaderFromSourceCode(QOpenGLShader::Compute, compute_shader_source.data()) || !m_compute_cache_program->link() || !m_compute_cache_program->bind()) {
                std::cerr << "Error GLScene::recompileShaders : could'nt compile or link cache compute shader : \n" << m_compute_cache_program->log().toStdString() << std::endl;
            } else {
                std::cout << "m_compute_cache_program compiled !" << std::endl;
                m_compute_cache_program->release();
            }
        }
    }

    m_grid_updated = true;
}

void GLScene::keyPressEvent(QKeyEvent *_event) {
    if (_event->isAutoRepeat())
        return;
    m_pressed_keys.insert(_event->key());
}

void GLScene::keyReleaseEvent(QKeyEvent *_event) {
    if (_event->isAutoRepeat())
        return;
    m_pressed_keys.remove(_event->key());
}

void GLScene::focusInEvent(QFocusEvent *) {
    if (!isValid())
        return;
    makeCurrent();
    recompileShaders();
    doneCurrent();
    update();
}

void GLScene::focusOutEvent(QFocusEvent *_event) {
    m_pressed_keys.clear();
    QOpenGLWidget::focusOutEvent(_event);
}

void GLScene::wheelEvent(QWheelEvent *_event) {
    m_camera.onWheel(_event);
    emit camPosChanged(m_camera.m_cam_pos);
    update();
}

void GLScene::mousePressEvent(QMouseEvent *_event) {
    if (_event->button() == Qt::LeftButton) {
        setCursor(Qt::BlankCursor);
        m_has_last_mouse_pos = false;
    }
}
void GLScene::mouseReleaseEvent(QMouseEvent *_event) {
    if (_event->button() == Qt::LeftButton) {
        unsetCursor();
        m_has_last_mouse_pos = false;
    }
}
void GLScene::mouseMoveEvent(QMouseEvent *_event) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QPointF pos = _event->position();
#else
    QPointF pos = _event->localPos();
#endif
    if (m_has_last_mouse_pos && _event->buttons() & Qt::MouseButton::LeftButton) {
        QVector2D delta(pos - m_last_mouse_pos);
        m_camera.onMouseMove(delta);
        emit camPosChanged(m_camera.m_cam_pos);
        update();
    }
    m_last_mouse_pos = pos;
    m_has_last_mouse_pos = true;
}
void GLScene::leaveEvent(QEvent *) {
    m_has_last_mouse_pos = false;
}

void GLScene::setTemporalFilterSize(int _size) {
    m_temporal_filter_size = _size;
    makeCurrent();
    recreateOutputTexture(size().width(), size().height());
    doneCurrent();
    emit temporalFilterSizeChanged(m_temporal_filter_size);
    update();
}
void GLScene::setDisplayType(DisplayType _type) {
    m_display_type = _type;
    makeCurrent();
    recompileShaders();
    doneCurrent();
    emit displayTypeChanged(m_display_type);
    update();
}
void GLScene::setLinearGridTextureSample(bool _enabled) {
    m_linear_grid_texture_sample = _enabled;
    setGridTextureFilter();
    emit linearGridTextureSampleChanged(m_linear_grid_texture_sample);
    update();
}
void GLScene::setDoCacheDensitiesToSun(bool _enabled) {
    m_do_cache_densities_to_sun = _enabled;
    emit doCacheDensitiesToSunChanged(m_do_cache_densities_to_sun);
    update();
}
void GLScene::setDensitiesToSunFactor(uint _densities_to_sun_factor) {
    m_densities_to_sun_factor = _densities_to_sun_factor;
    recreateGridTexture();
    emit densitiesToSunFactorChanged(m_densities_to_sun_factor);
    m_grid_updated = true;
    update();
}
void GLScene::setScatteringCoefs(const QVector3D &_scattering_coefs) {
    m_scattering_coefs = _scattering_coefs;
    emit scatteringCoefsChanged(_scattering_coefs);
    update();
}
void GLScene::setScatteringCoefsAxis(uint8_t axis, double v) {
    m_scattering_coefs[axis] = v;
    emit camPosChanged(m_scattering_coefs);
    update();
}
void GLScene::setSunPos(const QVector3D &_sun_pos) {
    m_sun_pos = _sun_pos;
    emit sunPosChanged(_sun_pos);
    update();
}
void GLScene::setSunPosAxis(uint8_t axis, double v) {
    m_sun_pos[axis] = v;
    emit camPosChanged(m_sun_pos);
    update();
}
void GLScene::setCamType(Camera::ControlType _type) {
    m_camera.setType(_type);
    emit camTypeChanged(m_camera.m_type);
    update();
}
void GLScene::cycleCamType() {
    m_camera.CycleType();
    emit camTypeChanged(m_camera.m_type);
    update();
}
void GLScene::setCamPos(const QVector3D &_cam_pos) {
    m_camera.m_cam_pos = _cam_pos;
    m_camera.refresh();
    emit camPosChanged(m_camera.m_cam_pos);
    update();
}
void GLScene::setCamPosAxis(uint8_t axis, double v) {
    m_camera.m_cam_pos[axis] = v;
    m_camera.refresh();
    emit camPosChanged(m_camera.m_cam_pos);
    update();
}
void GLScene::setCamFovy(float _fovy) {
    m_camera.m_fovy = _fovy;
    m_camera.refresh();
    emit camFovyChanged(m_camera.m_fovy);
    update();
}
void GLScene::setCamNearFar(const QVector2D &_near_far) {
    m_camera.m_near_far = _near_far;
    m_camera.refresh();
    emit camNearFarChanged(m_camera.m_near_far);
    update();
}
void GLScene::setCamRotationSpeed(float _rotation_speed) {
    m_camera.m_rotation_speed = _rotation_speed;
    m_camera.refresh();
    emit camRotationSpeedChanged(m_camera.m_rotation_speed);
    update();
}
void GLScene::setCamFreeCamSpeed(float _free_cam_speed) {
    m_camera.m_free_cam_speed = _free_cam_speed;
    m_camera.refresh();
    emit camFreeSpeedChanged(m_camera.m_free_cam_speed);
    update();
}
void GLScene::setCamDistanceToCenter(float _distance_to_center) {
    m_camera.m_distance_to_center = _distance_to_center;
    m_camera.refresh();
    emit camDistanceToCenterChanged(m_camera.m_distance_to_center);
    update();
}
void GLScene::setCamZoomRate(float _zoom_rate) {
    m_camera.m_zoom_rate = _zoom_rate;
    m_camera.refresh();
    emit camZoomRateChanged(m_camera.m_zoom_rate);
    update();
}
void GLScene::setCamZoomRange(const QVector2D &_zoom_range) {
    m_camera.m_zoom_range = _zoom_range;
    m_camera.refresh();
    emit camZoomRangeChanged(m_camera.m_zoom_range);
    update();
}
void GLScene::setCamElasticity(float _elasticity) {
    m_camera.m_elasticity = _elasticity;
    m_camera.refresh();
    emit camElasticityChanged(m_camera.m_elasticity);
    update();
}
void GLScene::setGridsize(uint x, uint y, uint z) {
    m_grid.reset(new EulerianFluidGrid(glm::uvec3(x, y, z)));
    m_grid_updated = true;

    // m_grid->setDensity(1.f);
    //m_grid->setDensity(0.3f);
    // m_grid->randomizeDensity();
    // m_grid->presetTopHalf();
    // m_grid->presetDensityRandom();
    m_grid->presetSphere();
    // m_grid->forEachCell([](size_t, const glm::uvec3 &, float &_density) { _density = 0.f; });
    // m_grid->forEachCell([](size_t, const glm::uvec3 &_pos, float &_density) { _density = _pos.x == 0 || _pos.y == 0 || _pos.z == 0; });
    // m_grid->forEachCell([y](size_t, const glm::uvec3 &_pos, float &_density) { _density = static_cast<float>(_pos.y) / (y+1); });
    // m_grid->forEachCell([y](size_t, const glm::uvec3 &_pos, float &_density) {
    //     float base_density = static_cast<float>(_pos.y+1) / y;
    //     float random_factor = static_cast<float>(rand()) / RAND_MAX;
    //     _density = std::clamp(base_density + 0.25f * (random_factor - 0.5f), 0.f, 1.f);
    //  });

    recreateGridTexture();
    emit gridSizeChanged(m_grid->getSize());
}
void GLScene::setUpdateLoopEnabled(bool _enabled) {
    m_update_loop_enabled = _enabled;
    emit updateLoopEnabledChanged(m_update_loop_enabled);
    update();
}
void GLScene::setUseCustomDeltaTime(bool _enabled) {
    m_use_custom_delta_time = _enabled;
    emit useCustomDeltaTimeChanged(m_use_custom_delta_time);
    update();
}
void GLScene::setCustomDeltaTime(float _delta_time) {
    m_custom_delta_time = _delta_time;
    emit customDeltaTimeChanged(_delta_time);
}

void GLScene::sendSignals() const {
    emit temporalFilterSizeChanged(m_temporal_filter_size);
    emit displayTypeChanged(m_display_type);
    emit doCacheDensitiesToSunChanged(m_do_cache_densities_to_sun);
    emit densitiesToSunFactorChanged(m_densities_to_sun_factor);
    emit linearGridTextureSampleChanged(m_linear_grid_texture_sample);
    emit scatteringCoefsChanged(m_scattering_coefs);
    emit sunPosChanged(m_sun_pos);

    emit camTypeChanged(m_camera.m_type);
    emit camPosChanged(m_camera.m_cam_pos);
    emit camFovyChanged(m_camera.m_fovy);
    emit camNearFarChanged(m_camera.m_near_far);
    emit camRotationSpeedChanged(m_camera.m_rotation_speed);
    emit camFreeSpeedChanged(m_camera.m_free_cam_speed);
    emit camDistanceToCenterChanged(m_camera.m_distance_to_center);
    emit camZoomRateChanged(m_camera.m_zoom_rate);
    emit camZoomRangeChanged(m_camera.m_zoom_range);
    emit camElasticityChanged(m_camera.m_elasticity);

    emit gridSizeChanged(m_grid->getSize());
    emit updateLoopEnabledChanged(m_update_loop_enabled);
    emit useCustomDeltaTimeChanged(m_use_custom_delta_time);
    emit customDeltaTimeChanged(m_custom_delta_time);
}
