#include "Grid.hpp"
#include "glm/ext/vector_uint3.hpp"
#include <iostream>
#include <functional>


/*
TODO list :
- Make a version of ForEachCell that uses the return value of the function instead of a pointer (probably won't change much)
- Make pressure solver use density (how ?)
- Incomplete Cholesky (HOW ?)
*/

const float GRAVITY = -9.81f;     // in m.s-2
const float WATER_DENSITY = 1.f;  // in g/mL
const float AIR_DENSITY = 0.02f;  // in g/mL  (greater than real density to simplify the solve)



// Interpolate a 3D based grid
float sample(const GridBase<float> & p_field, const glm::vec3 & p_position, const float p_default) {
    glm::ivec3 cell_position = glm::floor(p_position);
    glm::vec3 t = p_position - glm::vec3(cell_position);

    float lx_ly_lz = p_field.getCellOrElse(cell_position, p_default);
    float hx_ly_lz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 0, 0), p_default);
    float lx_hy_lz = p_field.getCellOrElse(cell_position + glm::ivec3(0, 1, 0), p_default);
    float hx_hy_lz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 1, 0), p_default);
    float lx_ly_hz = p_field.getCellOrElse(cell_position + glm::ivec3(0, 0, 1), p_default);
    float hx_ly_hz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 0, 1), p_default);
    float lx_hy_hz = p_field.getCellOrElse(cell_position + glm::ivec3(0, 1, 1), p_default);
    float hx_hy_hz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 1, 1), p_default);

    float lx_ly = lerp(lx_ly_lz, lx_ly_hz, t.z);
    float hx_ly = lerp(hx_ly_lz, hx_ly_hz, t.z);
    float lx_hy = lerp(lx_hy_lz, lx_hy_hz, t.z);
    float hx_hy = lerp(hx_hy_lz, hx_hy_hz, t.z);


    float lx = lerp(lx_ly, lx_hy, t.y);
    float hx = lerp(hx_ly, hx_hy, t.y);

    return lerp(lx, hx, t.x);
}


// Convert the % of water of the cell into physical density used for formulas
float getPhysicalDensity(const float d) {
    return lerp(AIR_DENSITY, WATER_DENSITY, std::clamp(d, 0.f, 1.f));
}


// Iterate over neighbors of a cell
void forEachNeighbor(const glm::uvec3 & cell, const std::function<void(const glm::uvec3 &)> f) {
    glm::uvec3 neighbor = cell;

    neighbor.x = cell.x + 1u;
    f(neighbor);
    neighbor.x = cell.x - 1u;
    f(neighbor);
    neighbor.x = cell.x;

    neighbor.y = cell.y + 1u;
    f(neighbor);
    neighbor.y = cell.y - 1u;
    f(neighbor);
    neighbor.y = cell.y;

    neighbor.z = cell.z + 1u;
    f(neighbor);
    neighbor.z = cell.z - 1u;
    f(neighbor);
    neighbor.z = cell.z;
}



void EulerianFluidGrid::updateNeighborCount(){
    m_neighbor_count.setEachCell(
        [&](const glm::uvec3 & cell) {
            uint8_t neighbor_count = 0;

            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(+1, 0, 0)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(-1, 0, 0)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, +1, 0)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, -1, 0)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, 0, +1)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, 0, -1)) ? 1 : 0;

            return neighbor_count;
        }
    );
}


// Sample the velocity in between cell indices
glm::vec3 EulerianFluidGrid::sampleVelocity(const glm::vec3 & p_position) const {
    return glm::vec3(
        sample(m_velocity_x, p_position - glm::vec3(0.5f, 0.0f, 0.0f), 0.f),
        sample(m_velocity_y, p_position - glm::vec3(0.0f, 0.5f, 0.0f), 0.f),
        sample(m_velocity_z, p_position - glm::vec3(0.0f, 0.0f, 0.5f), 0.f)
    );
}


GridBase<float> EulerianFluidGrid::advect(const GridBase<float> & p_field, const float p_delta_time, const glm::vec3 & p_offset) const {
    GridBase<float> new_field = GridBase<float>(p_field.getSize(), 0.f);

    new_field.forEachCell(
        [&](const glm::uvec3 & cell, float & quantity) {
            glm::vec3 velocity = sampleVelocity(glm::vec3(cell) + p_offset);
            quantity = sample(p_field, glm::vec3(cell) - p_delta_time * velocity / m_world_cell_size, 0.f);
        }
    );

    return new_field;
}


// TODO : Replace with mem::copy
void replace(GridBase<float> & p_old_field, const GridBase<float> & p_new_field) {
    // p_old_field.getDataVector() = p_new_field.getDataVector();
    // p_old_field = p_new_field;

    p_old_field.forEachCell(
        [&](size_t index, float & quantity){
            quantity = p_new_field.getDataVector()[index];
        }
    );
}


void EulerianFluidGrid::advection(float p_delta_time) {
    GridBase<float> new_velocity_x = advect(m_velocity_x, p_delta_time, glm::vec3(0.5f, 0.0f, 0.0f));
    GridBase<float> new_velocity_y = advect(m_velocity_y, p_delta_time, glm::vec3(0.0f, 0.5f, 0.0f));
    GridBase<float> new_velocity_z = advect(m_velocity_z, p_delta_time, glm::vec3(0.0f, 0.0f, 0.5f));

    replace(
        m_density,
        advect(m_density, p_delta_time, glm::vec3(0.f, 0.f, 0.f))
    );

    replace(m_velocity_x, new_velocity_x);
    replace(m_velocity_y, new_velocity_y);
    replace(m_velocity_z, new_velocity_z);
}


void EulerianFluidGrid::integrateVelocity(float p_delta_time) {
    m_velocity_y.forEachCell(
        [p_delta_time](float & p_velocity){
            float acceleration = 0.f;  // in m.s-2
            acceleration += GRAVITY;
            p_velocity += acceleration * p_delta_time;
        }
    );

    // Some hardcoded turbine to make sure the fluid moves
    // m_velocity_x.forEachCell(
    //     [p_delta_time](const glm::uvec3 & p_cell, float & p_velocity) {
    //         if (p_cell.x != 32 or p_cell.y != 32 or p_cell.z != 32){
    //             return;
    //         }
    //
    //         float acceleration = 0.f;  // in m.s-2
    //         acceleration += 100.f;
    //         p_velocity += acceleration * p_delta_time;
    //     }
    // );
}



glm::vec3 EulerianFluidGrid::getCellDivergenceVector(const glm::uvec3 & p_cell_index) const {
    float div_x = 0.f;
    float div_y = 0.f;
    float div_z = 0.f;

    div_x += isCellFluid(glm::ivec3(p_cell_index) + glm::ivec3(+1, 0, 0)) ? m_velocity_x.getCell(p_cell_index                      ) : 0.f;
    div_x -= isCellFluid(glm::ivec3(p_cell_index) + glm::ivec3(-1, 0, 0)) ? m_velocity_x.getCell(p_cell_index - glm::uvec3(1, 0, 0)) : 0.f;

    div_y += isCellFluid(glm::ivec3(p_cell_index) + glm::ivec3(0, +1, 0)) ? m_velocity_y.getCell(p_cell_index                      ) : 0.f;
    div_y -= isCellFluid(glm::ivec3(p_cell_index) + glm::ivec3(0, -1, 0)) ? m_velocity_y.getCell(p_cell_index - glm::uvec3(0, 1, 0)) : 0.f;

    div_z += isCellFluid(glm::ivec3(p_cell_index) + glm::ivec3(0, 0, +1)) ? m_velocity_z.getCell(p_cell_index                      ) : 0.f;
    div_z -= isCellFluid(glm::ivec3(p_cell_index) + glm::ivec3(0, 0, -1)) ? m_velocity_z.getCell(p_cell_index - glm::uvec3(0, 0, 1)) : 0.f;

    return glm::vec3(div_x, div_y, div_z);
}


float EulerianFluidGrid::getCellDivergence(const glm::uvec3 & p_cell_index) const {
    glm::vec3 div = getCellDivergenceVector(p_cell_index);
    return div.x + div.y + div.z;
}


/*float EulerianFluidGrid::getCellAverageSurroundingPressure(const glm::uvec3 & p_cell) const {
    float average_pressure = 0.f;

    // Since pressure is 0 in solid cells, only an out of bound check (through getCellOrElse) is needed

    glm::ivec3 i_cell = glm::ivec3(p_cell);

    average_pressure += m_pressure.getCellOrElse(i_cell + glm::ivec3(+1, 0, 0), 0.f);
    average_pressure += m_pressure.getCellOrElse(i_cell + glm::ivec3(-1, 0, 0), 0.f);
    average_pressure += m_pressure.getCellOrElse(i_cell + glm::ivec3(0, +1, 0), 0.f);
    average_pressure += m_pressure.getCellOrElse(i_cell + glm::ivec3(0, -1, 0), 0.f);
    average_pressure += m_pressure.getCellOrElse(i_cell + glm::ivec3(0, 0, +1), 0.f);
    average_pressure += m_pressure.getCellOrElse(i_cell + glm::ivec3(0, 0, -1), 0.f);

    return (neighbor_count == 0) ? 0. : average_pressure / m_neighbor_count.getCell(p_cell);
}*/


SurroundingPressureData EulerianFluidGrid::getCellSurroundingPressureData(const glm::uvec3 & p_cell) const {
    SurroundingPressureData result{0.f, 0.f};

    // Since pressure is 0 in solid cells, only an out of bound check (through getCellOrElse) is needed

    forEachNeighbor(p_cell, [&](const glm::uvec3 & neighbor){
        float density = 1.f / getPhysicalDensity(m_density.getCellOrElse(neighbor, 0.f));

        result.density += density;
        result.weighted_pressure += density * m_pressure.getCellOrElse(neighbor, 0.f);
    });

    return result;
}


void EulerianFluidGrid::computeConductance() {
    // the inverse of the physical density at the face between cells (so average of the two cells)

    m_conductance_x.setEachCell([&](const glm::uvec3 & cell){
        glm::uvec3 neighbor = cell;
        neighbor.x += 1u;
        if (not isCellFluid(cell) or not isCellFluid(neighbor)) return 0.f;
        return 2.f / (getPhysicalDensity(m_density.getCell(cell)) + getPhysicalDensity(m_density.getCell(neighbor)));
    });

    m_conductance_y.setEachCell([&](const glm::uvec3 & cell){
        glm::uvec3 neighbor = cell;
        neighbor.y += 1u;
        if (not isCellFluid(cell) or not isCellFluid(neighbor)) return 0.f;
        return 2.f / (getPhysicalDensity(m_density.getCell(cell)) + getPhysicalDensity(m_density.getCell(neighbor)));
    });

    m_conductance_z.setEachCell([&](const glm::uvec3 & cell){
        glm::uvec3 neighbor = cell;
        neighbor.z += 1u;
        if (not isCellFluid(cell) or not isCellFluid(neighbor)) return 0.f;
        return 2.f / (getPhysicalDensity(m_density.getCell(cell)) + getPhysicalDensity(m_density.getCell(neighbor)));
    });
}



void EulerianFluidGrid::pressureSolverStep(const float p_delta_time) {
    m_pressure.forEachCell(
        [&](const glm::uvec3 & cell_pos, float & pressure) {
            if (not m_fluid.getCell(cell_pos)) {
                pressure = 0.f;
                return;
            }

            SurroundingPressureData surrounding_pressure_data = getCellSurroundingPressureData(cell_pos);
            glm::vec3 div = m_divergence.getCell(cell_pos);
            pressure = surrounding_pressure_data.weighted_pressure - (div.x + div.y + div.z) / (surrounding_pressure_data.density * p_delta_time);
        }
    );
}


void EulerianFluidGrid::solvePressure(const float p_delta_time) {

    // Bake divergence
    m_divergence.forEachCell(
        [&](const glm::vec3 & cell, glm::vec3 & divergence) {
            divergence = getCellDivergenceVector(cell);
        }
    );

    for (uint i = 0 ; i < 100 ; i++) {
        computeConductance();
        pressureSolverStep(p_delta_time);
    }
}


void EulerianFluidGrid::projection(const float p_delta_time) {
    solvePressure(p_delta_time);

     m_velocity_x.forEachCell(
        [&](const glm::uvec3 & p_cell, float & velocity){
            glm::uvec3 neighbor = p_cell + glm::uvec3(1, 0, 0);
            if (not m_fluid.getCell(p_cell) or not m_fluid.getCell(neighbor)) {
                velocity = 0.f;
                return;
            }
            float pressure_delta = m_pressure.getCell(neighbor) - m_pressure.getCell(p_cell);
            velocity -= (p_delta_time / m_world_cell_size.x) * pressure_delta;
        }
    );


    m_velocity_y.forEachCell(
        [&](const glm::uvec3 & p_cell, float & velocity){
            glm::uvec3 neighbor = p_cell + glm::uvec3(0, 1, 0);
            if (not m_fluid.getCell(p_cell) or not m_fluid.getCell(neighbor)) {
                velocity = 0.f;
                return;
            }
            float pressure_delta = m_pressure.getCell(neighbor) - m_pressure.getCell(p_cell);
            velocity -= (p_delta_time / m_world_cell_size.y) * pressure_delta;
        }
    );

    m_velocity_z.forEachCell(
        [&](const glm::uvec3 & p_cell, float & velocity){
            glm::uvec3 neighbor = p_cell + glm::uvec3(0, 0, 1);
            if (not m_fluid.getCell(p_cell) or not m_fluid.getCell(neighbor)) {
                velocity = 0.f;
                return;
            }
            float pressure_delta = m_pressure.getCell(neighbor) - m_pressure.getCell(p_cell);
            velocity -= (p_delta_time / m_world_cell_size.z) * pressure_delta;
        }
    );
}

void EulerianFluidGrid::endStep() {

}

/*
    Integrate physics by one time step.
    A step is decomposed in the following steps :
    - Advection : Move the fluid (and each of its quantities) around
    - Forces : Integrate external forces like gravity, wind, ...
    - Pressure : Solve the divergence 
    - Some housekeeping like boundary conditions, water volume correction, ect
*/
void EulerianFluidGrid::update(float p_delta_time) {
    advection(p_delta_time);
    integrateVelocity(p_delta_time);
    projection(p_delta_time);
    // endStep();
}