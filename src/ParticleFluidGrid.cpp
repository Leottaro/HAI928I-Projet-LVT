#include "FluidGrid.hpp"
#include "GridBase.hpp"
#include <ParticleFluidGrid.hpp>
#include <cstdint>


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
    // printf("[PART] pos before : (%f, %f, %f)\n", m_position[0].x, m_position[0].y, m_position[0].z);
    size_t n = getParticleCount();
    for (size_t i = 0 ; i < n ; i++) {
        m_position[i] += p_delta_time * m_velocity[i];
    }
    // printf("[PART] pos after  : (%f, %f, %f)\n", m_position[0].x, m_position[0].y, m_position[0].z);
}


void ParticlePage::clear() {
    m_position.clear();
    m_velocity.clear();
}


void ParticleFluidGrid::spawnParticle(const glm::uvec3 & cell) {
    const glm::vec3 random_pos(
        static_cast<float>(rand()) / RAND_MAX - 0.5f,
        static_cast<float>(rand()) / RAND_MAX - 0.5f,
        static_cast<float>(rand()) / RAND_MAX - 0.5f
    );

    m_particles.spawnParticle(
        gridToWorld(glm::vec3(cell) + random_pos),
        glm::vec3(0.f, 0.f, 0.f)
    );
}


void ParticleFluidGrid::afterPreset() {

    m_particles.clear();

    m_density.forEachCell([&](const glm::uvec3 & cell, float & density){
        size_t particle_count = density / PARTICLE_DENSITY;

        density = float(particle_count) * PARTICLE_DENSITY;  // Clamp density

        for (uint i = 0 ; i < particle_count ; i++){
            spawnParticle(cell);
        }
    });

    FluidGrid::afterPreset();

    // printf("[PART] %ld particles spawned\n", m_particles.getParticleCount());
}


void ParticleFluidGrid::transferVelocityParticlesToGrid() {
    m_density.setEachCell(0.f);
    
    m_velocity_x.setEachCell(0.f);
    m_velocity_y.setEachCell(0.f);
    m_velocity_z.setEachCell(0.f);

    m_weight_x.setEachCell(0.f);
    m_weight_y.setEachCell(0.f);
    m_weight_z.setEachCell(0.f);

    m_state.forEachCell([](uint8_t & state) {
        state = (state == CELL_SOLID) ? CELL_SOLID : CELL_AIR;
    });

    // TODO : Use SIMD here instead
    size_t n = m_particles.getParticleCount();
    for (size_t i = 0 ; i < n ; i++){
        glm::vec3 grid_pos = worldToGrid(m_particles.m_position[i]);
        glm::ivec3 grid_index = glm::clamp(glm::ivec3(grid_pos), glm::ivec3(0, 0, 0), glm::ivec3(m_size) - 1);
        m_density.getCellRef(grid_index) += PARTICLE_DENSITY;
        m_state.setCell(grid_index, CELL_FLUID);
        distributeWeightedVelocity(grid_pos, m_particles.m_velocity[i]);
    }

    weightVelocity();
}


void ParticleFluidGrid::transferVelocityGridToParticles() {
    // TODO : Use SIMD here instead
    // printf("[PART] velocity before transfer : (%f, %f, %f)\n", m_particles.m_velocity[0].x, m_particles.m_velocity[0].y, m_particles.m_velocity[0].z);
    size_t n = m_particles.getParticleCount();
    for (size_t i = 0 ; i < n ; i++){
        glm::vec3 grid_pos = worldToGrid(m_particles.m_position[i]);
        m_particles.m_velocity[i] = sampleVelocity(grid_pos);
    }
    // printf("[PART] velocity after  transfer : (%f, %f, %f)\n", m_particles.m_velocity[0].x, m_particles.m_velocity[0].y, m_particles.m_velocity[0].z);
}



void ParticleFluidGrid::advection(const float p_delta_time) {
    // printf("[GRID] density before transfer : %f\n", m_density.getCell(glm::uvec3(1, 31, 1)));
    // printf("[GRID] vel     before transfer : (%f, %f, %f)\n", m_velocity_x.getCell(glm::uvec3(1, 31, 1)), m_velocity_y.getCell(glm::uvec3(1, 31, 1)), m_velocity_z.getCell(glm::uvec3(1, 31, 1)));
    transferVelocityGridToParticles();
    m_particles.update(p_delta_time);
    transferVelocityParticlesToGrid();
    // printf("[GRID] density after  transfer : %f\n", m_density.getCell(glm::uvec3(1, 31, 1)));
    // printf("[GRID] vel     after  transfer : (%f, %f, %f)\n", m_velocity_x.getCell(glm::uvec3(1, 31, 1)), m_velocity_y.getCell(glm::uvec3(1, 31, 1)), m_velocity_z.getCell(glm::uvec3(1, 31, 1)));

    // GridBase<float> test_grid(glm::uvec3(2, 2, 2));
    // test_grid.setEachCell(0.f);
    // test_grid.forEachCell([](const glm::uvec3 & cell, float & value){
    //     printf("cell : (%u, %u, %u), value : %f\n", cell.x, cell.y, cell.z, value);
    // });
    // distribute(test_grid, glm::vec3(1.0, 1.0, 1.0), 1.);
    // test_grid.forEachCell([](const glm::uvec3 & cell, float & value){
    //     printf("cell : (%u, %u, %u), value : %f\n", cell.x, cell.y, cell.z, value);
    // });
}


void ParticleFluidGrid::endStep() {
    
}


ParticleFluidGrid::ParticleFluidGrid(const glm::uvec3 & p_size):
    FluidGrid(p_size)
{
    m_variable_density = false;
}