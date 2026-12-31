#include "Grid.hpp"
#include "glm/ext/vector_uint3.hpp"
#include "glm/geometric.hpp"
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

const float SHARPNESS = 1.03f;



// Interpolate a 3D based grid
float sample(const GridBase<float> & p_field, const glm::vec3 & p_position, const float p_default) {
    glm::ivec3 cell_position = glm::floor(p_position);
    glm::vec3 t = p_position - glm::vec3(cell_position);

    float lx_ly_lz = p_field.getCellOrElse(cell_position, 0.f);
    float hx_ly_lz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 0, 0), 0.f);
    float lx_hy_lz = p_field.getCellOrElse(cell_position + glm::ivec3(0, 1, 0), 0.f);
    float hx_hy_lz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 1, 0), 0.f);
    float lx_ly_hz = p_field.getCellOrElse(cell_position + glm::ivec3(0, 0, 1), 0.f);
    float hx_ly_hz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 0, 1), 0.f);
    float lx_hy_hz = p_field.getCellOrElse(cell_position + glm::ivec3(0, 1, 1), 0.f);
    float hx_hy_hz = p_field.getCellOrElse(cell_position + glm::ivec3(1, 1, 1), 0.f);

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
inline void forEachNeighbor(const glm::uvec3 & cell, const std::function<void(const glm::uvec3 &)> f) {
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


// Iterate over neighbors of a cell
// Because of the nature of staggered grids, the positive side of a cell share the same index, but the negative side has -1 on that axis
inline void forEachNeighborStaggered(
    const glm::uvec3 & cell,
    const std::function<void(const glm::uvec3 &, const float)> f,
    const GridBase<float> & grid_x,
    const GridBase<float> & grid_y,
    const GridBase<float> & grid_z,
    const float default_value = 0.f
) {
    glm::uvec3 neighbor = cell;

    neighbor.x = cell.x + 1u;
    f(neighbor, grid_x.getCellOrElse(cell, default_value));
    neighbor.x = cell.x - 1u;
    f(neighbor, grid_x.getCellOrElse(neighbor, default_value));
    neighbor.x = cell.x;

    neighbor.y = cell.y + 1u;
    f(neighbor, grid_y.getCellOrElse(cell, default_value));
    neighbor.y = cell.y - 1u;
    f(neighbor, grid_y.getCellOrElse(neighbor, default_value));
    neighbor.y = cell.y;

    neighbor.z = cell.z + 1u;
    f(neighbor, grid_z.getCellOrElse(cell, default_value));
    neighbor.z = cell.z - 1u;
    f(neighbor, grid_z.getCellOrElse(neighbor, default_value));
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
    GridBase<float> new_velocity_x = advect(m_velocity_x, p_delta_time, glm::vec3(0.5f, 0.0f, 0.0f), false);
    GridBase<float> new_velocity_y = advect(m_velocity_y, p_delta_time, glm::vec3(0.0f, 0.5f, 0.0f), false);
    GridBase<float> new_velocity_z = advect(m_velocity_z, p_delta_time, glm::vec3(0.0f, 0.0f, 0.5f), false);

    replace(
        m_density,
        advect(m_density, p_delta_time, glm::vec3(0.f, 0.f, 0.f), true)
    );

    m_density.forEachCell([](float & d) { d = std::clamp(0.5f + (d - 0.5f) * SHARPNESS, 0.f, 1.f); });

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

    // // Some hardcoded turbine to make sure the fluid moves
    // m_velocity_x.forEachCell(
    //     [&](const glm::uvec3 & p_cell, float & p_velocity) {
    //         if (p_cell.x != m_size.x / 2 or p_cell.y != m_size.y / 2 or p_cell.z != m_size.z / 2){
    //             return;
    //         }
    //             float acceleration = 0.f;  // in m.s-2
    //         acceleration += 10.f;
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


SurroundingPressureData EulerianFluidGrid::getCellSurroundingPressureData(const glm::uvec3 & p_cell) const {
    SurroundingPressureData result{0.f, 0.f};

    // Since pressure is 0 in solid cells, only an out of bound check (through getCellOrElse) is needed

    forEachNeighborStaggered(p_cell, [&](const glm::uvec3 & neighbor, const float conductance){
        result.conductance += conductance;
        result.weighted_pressure += conductance * m_pressure.getCellOrElse(neighbor, 0.f);
    }, m_conductance_x, m_conductance_y, m_conductance_z);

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



void EulerianFluidGrid::pressureSolverStep(const float dt) {
    const float dx = m_world_cell_size.x;

    m_pressure.forEachCell([&](const glm::uvec3 & c, float & pressure) {
        if (not m_fluid.getCell(c)) { pressure = 0.f; return; }

        float weight_sum = 0.f;
        float weighted_pressure = 0.f;

        auto addFace = [&](float beta, const glm::uvec3 & neighbor) {
            weight_sum += beta;
            weighted_pressure += beta * m_pressure.getCell(neighbor);
        };


        if (c.x + 1 < m_size.x) addFace(m_conductance_x.getCell(c),                     c + glm::uvec3(1,0,0));
        if (c.x > 0)            addFace(m_conductance_x.getCell(c - glm::uvec3(1,0,0)), c - glm::uvec3(1,0,0));
        if (c.y + 1 < m_size.y) addFace(m_conductance_y.getCell(c),                     c + glm::uvec3(0,1,0));
        if (c.y > 0)            addFace(m_conductance_y.getCell(c - glm::uvec3(0,1,0)), c - glm::uvec3(0,1,0));
        if (c.z + 1 < m_size.z) addFace(m_conductance_z.getCell(c),                     c + glm::uvec3(0,0,1));
        if (c.z > 0)            addFace(m_conductance_z.getCell(c - glm::uvec3(0,0,1)), c - glm::uvec3(0,0,1));

        if (weight_sum <= 0.f) { pressure = 0.f; return; }

        const glm::vec3 div = m_divergence.getCell(c);
        pressure = (weighted_pressure - dx * (div.x + div.y + div.z) / dt) / weight_sum;
    });
}


void EulerianFluidGrid::solvePressure(const float p_delta_time) {
    computeConductance();

    // Bake divergence
    m_divergence.forEachCell(
        [&](const glm::vec3 & cell, glm::vec3 & divergence) {
            divergence = getCellDivergenceVector(cell);
        }
    );

    for (uint i = 0 ; i < 100 ; i++) {
        pressureSolverStep(p_delta_time);
    }
}


void EulerianFluidGrid::projection(const float p_delta_time) {
    solvePressure(p_delta_time);

    m_velocity_x.forEachCell(
        [&](const glm::uvec3 & p_cell, float & velocity){
            const float conductance = m_conductance_x.getCell(p_cell);

            if (conductance <= 0.f) {
                velocity = 0.f;
                return;
            }

            float pressure_delta = m_pressure.getCell(p_cell + glm::uvec3(1, 0, 0)) - m_pressure.getCell(p_cell);
            velocity -= (p_delta_time / m_world_cell_size.x) * pressure_delta * conductance;
        }
    );


    m_velocity_y.forEachCell(
        [&](const glm::uvec3 & p_cell, float & velocity){
            const float conductance = m_conductance_y.getCell(p_cell);

            if (conductance <= 0.f) {
                velocity = 0.f;
                return;
            }

            float pressure_delta = m_pressure.getCell(p_cell + glm::uvec3(0, 1, 0)) - m_pressure.getCell(p_cell);
            velocity -= (p_delta_time / m_world_cell_size.y) * pressure_delta * conductance;
        }
    );

    m_velocity_z.forEachCell(
        [&](const glm::uvec3 & p_cell, float & velocity){
            const float conductance = m_conductance_z.getCell(p_cell);

            if (conductance <= 0.f) {
                velocity = 0.f;
                return;
            }

            float pressure_delta = m_pressure.getCell(p_cell + glm::uvec3(0, 0, 1)) - m_pressure.getCell(p_cell);
            velocity -= (p_delta_time / m_world_cell_size.z) * pressure_delta * conductance;
        }
    );
}


float EulerianFluidGrid::computeFluidVolume() const {
    float fluid_volume = 0.f;
    m_density.forEachCell([&fluid_volume](const float & density) {
        fluid_volume += density;
    });
    return fluid_volume;
}


void EulerianFluidGrid::beginStep() {
    // m_fluid_volume = computeFluidVolume();
}


void EulerianFluidGrid::endStep() {
    // fix fluid
    // float error = (m_fluid_volume - computeFluidVolume()) / float(m_size.x * m_size.y * m_size.z);
    // m_density.forEachCell([error](float & density) {
    //     density += error;
    // });

    double total = 0., weight = 0.;
    for (float d : m_density.getDataVector()) { total += d; weight += d * (1.f - d); }
    if (weight > 1e-6) {
        const float k = float((total - m_target_water) / weight);
        m_density.forEachCell([&](float & d) { d = std::clamp(d - k * d * (1.f - d), 0.f, 1.f); });
    }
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
    // beginStep();
    advection(p_delta_time);
    integrateVelocity(p_delta_time);
    projection(p_delta_time);
    endStep();
}

void EulerianFluidGrid::topHalfPreset() {
    m_fluid.setEachCell([](const glm::uvec3 &){ return 1.; });
    m_density.setEachCell(
        [&](const glm::uvec3 & cell){
            return cell.y >= m_size.y / 2 ? 1.f : 0.f;
        }
    );
    m_target_water = computeFluidVolume();

    m_velocity_x.setEachCell([&](const glm::uvec3 & cell) {
        return std::sin(0.1f * cell.x);
    });
}

void EulerianFluidGrid::inverseUPreset() {
    m_fluid.setEachCell([](const glm::uvec3 &){ return 1.; });
    m_density.setEachCell(
        [&](const glm::uvec3 & cell){
            return cell.x == 0 || cell.x == m_size.x-1 || cell.y == m_size.y-1 ? 1.f : 0.f;
        }
    );
    m_target_water = computeFluidVolume();

    m_velocity_x.setEachCell([&](const glm::uvec3 & cell) {
        return std::sin(0.1f * cell.x);
    });
}

void EulerianFluidGrid::topHalfCylinderPreset() {
    constexpr float TILT_FACTOR = 0.25f;
    constexpr float CYLINDER_RADIUS = 1.f / 6.f;
    m_fluid.setEachCell(
        [&](const glm::uvec3 & cell){
            const float centered_y = (float(cell.y) + 0.5f) / float(m_size.y) - 0.5f;
            const glm::vec2 centered_xz(
                (float(cell.x) + 0.5f) / float(m_size.x) - 0.5f - TILT_FACTOR * centered_y,
                (float(cell.z) + 0.5f) / float(m_size.z) - 0.5f
            );
            const float cylinder_radius = glm::length(centered_xz);
            return cylinder_radius <= CYLINDER_RADIUS ? 0.f : 1.f;
        }
    );
    m_density.setEachCell(
        [&](const glm::uvec3 & cell){
            return cell.y >= m_size.y / 2 ? 1.f : 0.f;
        }
    );
    m_target_water = computeFluidVolume();

    m_velocity_x.setEachCell([&](const glm::uvec3 & cell) {
        return std::sin(0.1f * cell.x);
    });
}