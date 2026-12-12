#pragma once

#include <FluidGrid.hpp>



// We implement a structure of array for SIMD operations
struct ParticlePage {
    std::vector<glm::vec3> m_position;
    std::vector<glm::vec3> m_velocity;

    inline size_t getParticleCount() const {
        return m_position.size();
    }

    size_t spawnParticle(const glm::vec3 & p_position, const glm::vec3 & p_velocity);
    void killParticle(size_t p_index);
    void update(float p_delta_time);
};


class ParticleFluidGrid: public FluidGrid {
    ParticlePage m_particles;

    void transferVelocityParticlesToGrid();
    void transferVelocityGridToParticles();

    virtual void advection(const float p_delta_time);

    

};