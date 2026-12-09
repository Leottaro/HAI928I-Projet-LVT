#include <FluidGridFLIP.hpp>


size_t ParticlePage::spawnParticle(const glm::vec3 & p_position, const glm::vec3 & p_velocity) {
    size_t index = m_position.size();
    m_position.push_back(p_position);
    m_velocity.push_back(p_velocity);
    return index;
}

void ParticlePage::killParticle(size_t p_index) {
    size_t n = m_position.size();

    std::swap(m_position[p_index], m_position[n - 1]);
    std::swap(m_velocity[p_index], m_velocity[n - 1]);

    m_position.pop_back();
    m_velocity.pop_back();
}


void ParticlePage::update(float p_delta_time) {
    // We step particles in the direction of their velocity, using 2nd order Runge Kutta

    // TODO : Use SIMD here instead
    size_t n = m_position.size();
    for (size_t i = 0 ; i < n ; i++) {
        m_velocity[i] += p_delta_time * m_velocity[i];
    }
}
