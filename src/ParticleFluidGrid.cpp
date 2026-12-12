#include <ParticleFluidGrid.hpp>


const float PARTICLE_DENSITY = 0.25f;


size_t ParticlePage::spawnParticle(const glm::vec3 & p_position, const glm::vec3 & p_velocity) {
    size_t index = getParticleCount();
    m_position.push_back(p_position);
    m_velocity.push_back(p_velocity);
    return index;
}


void ParticlePage::killParticle(size_t p_index) {
    size_t n = getParticleCount();

    std::swap(m_position[p_index], m_position[n - 1]);
    std::swap(m_velocity[p_index], m_velocity[n - 1]);

    m_position.pop_back();
    m_velocity.pop_back();
}


void ParticlePage::update(float p_delta_time) {
    // We step particles in the direction of their velocity

    // TODO : Use SIMD here instead
    size_t n = getParticleCount();
    for (size_t i = 0 ; i < n ; i++) {
        glm::vec3 acceleration(0.f, -9.81f, 0.f);
        m_velocity[i] += p_delta_time * acceleration;
        m_position[i] += p_delta_time * m_velocity[i];
    }
}



void ParticleFluidGrid::transferVelocityParticlesToGrid() {
    m_density.setEachCell(0.f);
    m_velocity_x.setEachCell(0.f);
    m_velocity_y.setEachCell(0.f);
    m_velocity_z.setEachCell(0.f);

    // TODO : Use SIMD here instead
    size_t n = m_particles.getParticleCount();
    for (size_t i = 0 ; i < n ; i++){
        glm::vec3 grid_pos = (m_particles.m_position[i] - m_world_pos) * m_world_cell_size;
        glm::ivec3 grid_index = glm::clamp(glm::ivec3(grid_pos), glm::ivec3(0, 0, 0), glm::ivec3(m_size) - 1);
        m_density.getCellRef(grid_index) += PARTICLE_DENSITY;
        distributeVelocity(grid_pos, m_particles.m_velocity[i]);
    }
}


void ParticleFluidGrid::transferVelocityGridToParticles() {
    // TODO : Use SIMD here instead
    size_t n = m_particles.getParticleCount();
    for (size_t i = 0 ; i < n ; i++){
        glm::vec3 grid_pos = (m_particles.m_position[i] - m_world_pos) * m_world_cell_size;
        m_particles.m_velocity[i] = sampleVelocity(grid_pos);
    }
}



void ParticleFluidGrid::advection(const float p_delta_time) {
    m_particles.update(p_delta_time);
}

