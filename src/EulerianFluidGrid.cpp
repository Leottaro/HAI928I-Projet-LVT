#include "FluidGrid.hpp"
#include <EulerianFluidGrid.hpp>


const float SHARPNESS = 1.03f;
const float GRAVITY = -9.81f;




EulerianFluidGrid::EulerianFluidGrid(const glm::uvec3 & p_size):
    FluidGrid(p_size)
{

}


void EulerianFluidGrid::afterPreset() {
    FluidGrid::afterPreset();
    m_target_water = 0.f;
    m_density.forEachCell([&](float & density){
        m_target_water += density;
    });
}


// TODO : Replace with mem::copy
void replaceGrid(GridBase<float> & p_old_field, const GridBase<float> & p_new_field) {
    // p_old_field.getDataVector() = p_new_field.getDataVector();
    // p_old_field = p_new_field;

    p_old_field.forEachCell(
        [&](size_t index, float & quantity){
            quantity = p_new_field.getDataVector()[index];
        }
    );
}


GridBase<float> EulerianFluidGrid::advect(const GridBase<float> & p_field, const float p_delta_time, const glm::vec3 & p_offset, const bool clamp) const {
    GridBase<float> new_field = GridBase<float>(p_field.getSize(), 0.f);

    new_field.forEachCell(
        [&](const glm::uvec3 & cell, float & quantity) {
            glm::vec3 position = glm::vec3(cell) + p_offset;

            // RK2
            glm::vec3 velocity = sampleVelocity(position);
            velocity = sampleVelocity(position - 0.5f * p_delta_time * velocity / m_world_cell_size);  // midpoint
            glm::vec3 back = glm::vec3(cell) - p_delta_time * velocity / m_world_cell_size;

            if (clamp) {
                back = glm::clamp(back, glm::vec3(0.f), glm::vec3(p_field.getSize()) - glm::vec3(1.f));
            }

            quantity = sample(p_field, back, 0.f);
        }
    );

    return new_field;
}


void EulerianFluidGrid::advection(const float p_delta_time){
    GridBase<float> new_velocity_x = advect(m_velocity_x, p_delta_time, glm::vec3(0.5f, 0.0f, 0.0f), false);
    GridBase<float> new_velocity_y = advect(m_velocity_y, p_delta_time, glm::vec3(0.0f, 0.5f, 0.0f), false);
    GridBase<float> new_velocity_z = advect(m_velocity_z, p_delta_time, glm::vec3(0.0f, 0.0f, 0.5f), false);

    replaceGrid(
        m_density,
        advect(m_density, p_delta_time, glm::vec3(0.f, 0.f, 0.f), true)
    );

    m_density.forEachCell([](float & d) { d = std::clamp(0.5f + (d - 0.5f) * SHARPNESS, 0.f, 1.f); });

    replaceGrid(m_velocity_x, new_velocity_x);
    replaceGrid(m_velocity_y, new_velocity_y);
    replaceGrid(m_velocity_z, new_velocity_z);
}



void EulerianFluidGrid::integrateVelocity(const float p_delta_time) {
    m_velocity_y.forEachCell(
        [p_delta_time](float & vel_y){
            float acceleration = 0.f;  // in m.s-2
            acceleration += GRAVITY;
            vel_y += acceleration * p_delta_time;
        }
    );
}


void EulerianFluidGrid::endStep() {
    // fix disappearing water
    double total = 0., weight = 0.;
    for (float d : m_density.getDataVector()) { total += d; weight += d * (1.f - d); }
    if (weight > 1e-6) {
        const float k = float((total - m_target_water) / weight);
        m_density.forEachCell([&](float & density) {
            density = std::clamp(density - k * density * (1.f - density), 0.f, 1.f);
        });
    }

    // Handle voids and sources
    for (const glm::uvec3 & source: m_sources) {
        float & density_at_source = m_density.getCellRef(source);
        m_target_water += 1.f - density_at_source;
        density_at_source = 1.f;
    }
    for (const glm::uvec3 & void_cell: m_voids) {
        float & density_at_void = m_density.getCellRef(void_cell);
        m_target_water -= density_at_void;
        density_at_void = 0.f;
    }
}