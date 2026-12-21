#include "glm/ext/vector_uint3.hpp"
#include <FluidGrid.hpp>
#include <cstdint>





const float WATER_DENSITY = 1.f;  // in g/mL
const float AIR_DENSITY = 0.02f;  // in g/mL  (greater than real density to simplify the solve)

const float GRAVITY = -9.81f;


FluidGrid::FluidGrid(const glm::uvec3& p_size):
    m_size(p_size),
    m_world_pos({-0.5f, -0.5f, -0.5f}),
    m_world_cell_size(1.f / p_size.x, 1.f / p_size.y, 1.f / p_size.z),

    m_state(p_size, CELL_AIR),
    m_neighbor_count(p_size, 0),

    m_density(p_size, 0.f),
    m_velocity_x(p_size - glm::uvec3(1, 0, 0), 0.f),
    m_velocity_y(p_size - glm::uvec3(0, 1, 0), 0.f),
    m_velocity_z(p_size - glm::uvec3(0, 0, 1), 0.f),
    m_weight_x(p_size - glm::uvec3(1, 0, 0), 0.f),
    m_weight_y(p_size - glm::uvec3(0, 1, 0), 0.f),
    m_weight_z(p_size - glm::uvec3(0, 0, 1), 0.f),

    m_pressure(p_size, 0.f),
    m_conductance_x(p_size - glm::uvec3(1, 0, 0), 0.f),
    m_conductance_y(p_size - glm::uvec3(0, 1, 0), 0.f),
    m_conductance_z(p_size - glm::uvec3(0, 0, 1), 0.f),
    m_divergence(p_size, glm::vec3(0.f, 0.f, 0.f)),

    m_solver_x(p_size.x * p_size.y * p_size.z),
    m_solver_b(p_size.x * p_size.y * p_size.z),
    m_solver_A(p_size.x * p_size.y * p_size.z, p_size.x * p_size.y * p_size.z)
{
    bakeNeighborCount();

    // Allocate coeffs for A
    m_pressure.forEachCell([&](size_t i, const glm::uvec3 & cell, float & pressure){
        size_t cell_index = cell.z * (m_size.y * m_size.x) + cell.y * m_size.x + cell.x;
        
        m_solver_A.insert(cell_index, cell_index);

        auto createFace = [&](const glm::uvec3 & neighbor) {
            size_t neighbor_index = neighbor.z * (m_size.y * m_size.x) + neighbor.y * m_size.x + neighbor.x;
            m_solver_A.insert(cell_index, neighbor_index);
        };

        if (cell.x + 1 < m_size.x) createFace(cell + glm::uvec3(1,0,0));
        if (cell.x > 0)            createFace(cell - glm::uvec3(1,0,0));
        if (cell.y + 1 < m_size.y) createFace(cell + glm::uvec3(0,1,0));
        if (cell.y > 0)            createFace(cell - glm::uvec3(0,1,0));
        if (cell.z + 1 < m_size.z) createFace(cell + glm::uvec3(0,0,1));
        if (cell.z > 0)            createFace(cell - glm::uvec3(0,0,1));
    });
}

//       ___     _   _                __       ___      _   _
//      / __|___| |_| |_ ___ _ _ ___ / _|___  / __| ___| |_| |_ ___ _ _ ___
//     | (_ / -_)  _|  _/ -_) '_(_-< > _|_ _| \__ \/ -_)  _|  _/ -_) '_(_-<
//      \___\___|\__|\__\___|_| /__/ \_____|  |___/\___|\__|\__\___|_| /__/
//

glm::vec3 FluidGrid::sampleVelocity(const glm::vec3 & p_position) const {
    return glm::vec3(
        sample(m_velocity_x, p_position - glm::vec3(0.5f, 0.0f, 0.0f), 0.f),
        sample(m_velocity_y, p_position - glm::vec3(0.0f, 0.5f, 0.0f), 0.f),
        sample(m_velocity_z, p_position - glm::vec3(0.0f, 0.0f, 0.5f), 0.f)
    );
}

void FluidGrid::distributeVelocity(const glm::vec3 & p_position, const glm::vec3 & p_velocity) {
    distribute(m_velocity_x, p_position - glm::vec3(0.5f, 0.0f, 0.0f), p_velocity.x);
    distribute(m_velocity_y, p_position - glm::vec3(0.0f, 0.5f, 0.0f), p_velocity.y);
    distribute(m_velocity_z, p_position - glm::vec3(0.0f, 0.0f, 0.5f), p_velocity.z);
}

void FluidGrid::distributeWeightedVelocity(const glm::vec3 & p_position, const glm::vec3 & p_velocity) {
    distributeVelocity(p_position, p_velocity);
    distribute(m_weight_x, p_position - glm::vec3(0.5f, 0.0f, 0.0f), 1.f);
    distribute(m_weight_y, p_position - glm::vec3(0.0f, 0.5f, 0.0f), 1.f);
    distribute(m_weight_z, p_position - glm::vec3(0.0f, 0.0f, 0.5f), 1.f);
}

void FluidGrid::weightVelocity() {
    m_velocity_x.forEachCell([&](const glm::uvec3 & cell, float & velocity){
        float weight = m_weight_x.getCell(cell);
        velocity = (weight > 1e-6) ? velocity / weight : 0.f;
    });

    m_velocity_y.forEachCell([&](const glm::uvec3 & cell, float & velocity){
        float weight = m_weight_y.getCell(cell);
        velocity = (weight > 1e-6) ? velocity / weight : 0.f;
    });

    m_velocity_z.forEachCell([&](const glm::uvec3 & cell, float & velocity){
        float weight = m_weight_z.getCell(cell);
        velocity = (weight > 1e-6) ? velocity / weight : 0.f;
    });
}

//      ___       _   _
//     | _ ) __ _| |_(_)_ _  __ _
//     | _ \/ _` | / / | ' \/ _` |
//     |___/\__,_|_\_\_|_||_\__, |
//

// Convert the % of water of the cell into physical density used for formulas
inline float getPhysicalDensity(const float d) {
    return lerp(AIR_DENSITY, WATER_DENSITY, std::clamp(d, 0.f, 1.f));
}

void FluidGrid::bakeNeighborCount() {
    m_neighbor_count.setEachCell(
        [&](const glm::uvec3 & cell) {
            uint8_t neighbor_count = 0;

            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(1, 0, 0)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) - glm::ivec3(1, 0, 0)) ? 1 : 0;

            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, 1, 0)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) - glm::ivec3(0, 1, 0)) ? 1 : 0;

            neighbor_count += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, 0, 1)) ? 1 : 0;
            neighbor_count += isCellFluid(glm::ivec3(cell) - glm::ivec3(0, 0, 1)) ? 1 : 0;

            return neighbor_count;
        }
    );
}

void FluidGrid::bakeDivergence() {
    // Bake divergence
    m_divergence.setEachCell(
        [&](const glm::uvec3 & cell) {
            float div_x = 0.f;
            float div_y = 0.f;
            float div_z = 0.f;

            div_x += isCellFluid(glm::ivec3(cell) + glm::ivec3(1, 0, 0)) ? m_velocity_x.getCell(cell                      ) : 0.f;
            div_x -= isCellFluid(glm::ivec3(cell) - glm::ivec3(1, 0, 0)) ? m_velocity_x.getCell(cell - glm::uvec3(1, 0, 0)) : 0.f;

            div_y += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, 1, 0)) ? m_velocity_y.getCell(cell                      ) : 0.f;
            div_y -= isCellFluid(glm::ivec3(cell) - glm::ivec3(0, 1, 0)) ? m_velocity_y.getCell(cell - glm::uvec3(0, 1, 0)) : 0.f;

            div_z += isCellFluid(glm::ivec3(cell) + glm::ivec3(0, 0, 1)) ? m_velocity_z.getCell(cell                      ) : 0.f;
            div_z -= isCellFluid(glm::ivec3(cell) - glm::ivec3(0, 0, 1)) ? m_velocity_z.getCell(cell - glm::uvec3(0, 0, 1)) : 0.f;

            return glm::vec3(div_x, div_y, div_z);
        }
    );
}

void FluidGrid::bakeConductance() {
    // the inverse of the physical density at the face between cells (so average of the two cells)

    auto faceConductance = [&](const glm::uvec3 & cell_a, const glm::uvec3 & cell_b) {
        if (isCellSolid(cell_a) or isCellSolid(cell_b)) return 0.f;
        if (isCellAir(cell_a) and isCellAir(cell_b)) return 0.f;
        if (not m_variable_density) return 1.f / WATER_DENSITY;
        return 2.f / (getPhysicalDensity(m_density.getCell(cell_a)) + getPhysicalDensity(m_density.getCell(cell_b)));
    };

    m_conductance_x.setEachCell([&](const glm::uvec3 & cell){ return faceConductance(cell, cell + glm::uvec3(1, 0, 0)); });
    m_conductance_y.setEachCell([&](const glm::uvec3 & cell){ return faceConductance(cell, cell + glm::uvec3(0, 1, 0)); });
    m_conductance_z.setEachCell([&](const glm::uvec3 & cell){ return faceConductance(cell, cell + glm::uvec3(0, 0, 1)); });
}

//      ___                 _
//     | _ \_ _ ___ ___ __ _| |_ ___
//     |  _/ '_/ -_|_-</ -_)  _(_-<
//     |_| |_| \___/__/\___|\__/__/
//

// Solid grid preset

void FluidGrid::presetVoxelsEmpty() {
    m_state.setEachCell(CELL_AIR);
    m_sources.clear();
    m_voids.clear();
}

void FluidGrid::presetVoxelsSphere() {
    glm::ivec3 center = m_size / 2u;
    int radius = 0.3f * std::min(m_size.x, std::min(m_size.y, m_size.z));
    m_state.setEachCell([center, radius](const glm::uvec3 & cell){
        glm::ivec3 centered_cell = glm::ivec3(cell) - center;
        return (centered_cell.x * centered_cell.x + centered_cell.y * centered_cell.y + centered_cell.z * centered_cell.z <= radius * radius) ? CELL_SOLID : CELL_AIR;
    });

    m_sources.clear();
    m_voids.clear();

    // m_sources.push_back(glm::uvec3(m_size.x / 2, m_size.y - 1, m_size.z / 2));
    // m_sources.push_back(glm::uvec3(m_size.x / 2 + 1, m_size.y - 1, m_size.z / 2));
    // m_sources.push_back(glm::uvec3(m_size.x / 2, m_size.y - 1, m_size.z / 2 + 1));
    // m_sources.push_back(glm::uvec3(m_size.x / 2 + 1, m_size.y - 1, m_size.z / 2 + 1));
    // m_sources.push_back(glm::uvec3(m_size.x / 2, m_size.y - 2, m_size.z / 2));
    // m_sources.push_back(glm::uvec3(m_size.x / 2 + 1, m_size.y - 2, m_size.z / 2));
    // m_sources.push_back(glm::uvec3(m_size.x / 2, m_size.y - 2, m_size.z / 2 + 1));
    // m_sources.push_back(glm::uvec3(m_size.x / 2 + 1, m_size.y - 2, m_size.z / 2 + 1));
    //
    // m_voids.push_back(glm::uvec3(m_size.x / 2, 0, m_size.z / 2));
    // m_voids.push_back(glm::uvec3(m_size.x / 2 + 1, 0, m_size.z / 2));
    // m_voids.push_back(glm::uvec3(m_size.x / 2, 0, m_size.z / 2 + 1));
    // m_voids.push_back(glm::uvec3(m_size.x / 2 + 1, 0, m_size.z / 2 + 1));
}


void FluidGrid::presetDensityEmpty() {
    m_density.setEachCell(0.f);
}

void FluidGrid::presetDensityTopHalf() {
    m_density.setEachCell([&](const glm::uvec3 & cell){
        return (cell.y >= m_size.y / 2) ? 1.f : 0.f;
    });
}

void FluidGrid::presetDensityRandom() {
    m_density.setEachCell([](const glm::uvec3 & cell){
        return static_cast<float>(rand()) / RAND_MAX;
    });
}


void FluidGrid::presetVelocityNull() {
    m_velocity_x.setEachCell(0.f);
    m_velocity_y.setEachCell(0.f);
    m_velocity_z.setEachCell(0.f);
}

void FluidGrid::presetVelocityWave() {
    m_velocity_x.setEachCell([&](const glm::uvec3 & cell) {
        return std::sin(3.14f * cell.x / float(m_size.x - 1));
    });
    m_velocity_y.setEachCell(0.f);
    m_velocity_z.setEachCell(0.f);
}

void FluidGrid::presetTopHalf() {
    presetVoxelsEmpty();
    presetDensityTopHalf();
    presetVelocityWave();
    afterPreset();
}

void FluidGrid::presetSphere() {
    presetVoxelsSphere();
    presetDensityTopHalf();
    presetVelocityWave();
    afterPreset();
}

void FluidGrid::afterPreset() {
    bakeNeighborCount();

    // Every solid cell has 0 density
    m_density.forEachCell([&](const glm::uvec3 & cell, float & density){
        density = isCellSolid(cell) ? 0.f : density;
    });

    // Every air cell with non 0 density is fluid
    m_state.forEachCell([&](const glm::uvec3 & cell, uint8_t & state){
        if (state == CELL_AIR and m_density.getCell(cell) > 0.01f) {
            state = CELL_FLUID;
        }
    });
}


//      ___                              ___      _
//     | _ \_ _ ___ _______  _ _ _ ___  / __| ___| |_ _____ _ _
//     |  _/ '_/ -_|_-<_-< || | '_/ -_) \__ \/ _ \ \ V / -_) '_|
//     |_| |_| \___/__/__/\_,_|_| \___| |___/\___/_|\_/\___|_|
//

void FluidGrid::pressureSolverStep(const float p_delta_time) {
    const float dx = m_world_cell_size.x;

    m_pressure.forEachCell([&](const glm::uvec3 & cell, float & pressure) {
        if (isCellSolid(cell)) { pressure = 0.f; return; }

        float weight_sum = 0.f;
        float weighted_pressure = 0.f;

        auto addFace = [&](float beta, const glm::uvec3 & neighbor) {
            weight_sum += beta;
            weighted_pressure += beta * m_pressure.getCell(neighbor);
        };


        if (cell.x + 1 < m_size.x) addFace(m_conductance_x.getCell(cell),                     cell + glm::uvec3(1,0,0));
        if (cell.x > 0)            addFace(m_conductance_x.getCell(cell - glm::uvec3(1,0,0)), cell - glm::uvec3(1,0,0));
        if (cell.y + 1 < m_size.y) addFace(m_conductance_y.getCell(cell),                     cell + glm::uvec3(0,1,0));
        if (cell.y > 0)            addFace(m_conductance_y.getCell(cell - glm::uvec3(0,1,0)), cell - glm::uvec3(0,1,0));
        if (cell.z + 1 < m_size.z) addFace(m_conductance_z.getCell(cell),                     cell + glm::uvec3(0,0,1));
        if (cell.z > 0)            addFace(m_conductance_z.getCell(cell - glm::uvec3(0,0,1)), cell - glm::uvec3(0,0,1));

        if (weight_sum <= 0.f) { pressure = 0.f; return; }

        const glm::vec3 div = m_divergence.getCell(cell);
        pressure = (weighted_pressure - dx * (div.x + div.y + div.z) / p_delta_time) / weight_sum;
    });
}


void FluidGrid::solvePressure(const float p_delta_time) {
    bakeConductance();
    bakeDivergence();

    uint n = getCellCount();

    m_pressure.forEachCell([&](size_t i, const glm::uvec3 & cell, float & pressure){
        float weight_sum = 0.f;
        size_t cell_index = cell.z * (m_size.y * m_size.x) + cell.y * m_size.x + cell.x;

        auto addFace = [&](float beta, const glm::uvec3 & neighbor) {
            weight_sum += beta;
            size_t neighbor_index = neighbor.z * (m_size.y * m_size.x) + neighbor.y * m_size.x + neighbor.x;
            m_solver_A.coeffRef(cell_index, neighbor_index) = -beta;
        };

        if (cell.x + 1 < m_size.x) addFace(m_conductance_x.getCell(cell),                     cell + glm::uvec3(1,0,0));
        if (cell.x > 0)            addFace(m_conductance_x.getCell(cell - glm::uvec3(1,0,0)), cell - glm::uvec3(1,0,0));
        if (cell.y + 1 < m_size.y) addFace(m_conductance_y.getCell(cell),                     cell + glm::uvec3(0,1,0));
        if (cell.y > 0)            addFace(m_conductance_y.getCell(cell - glm::uvec3(0,1,0)), cell - glm::uvec3(0,1,0));
        if (cell.z + 1 < m_size.z) addFace(m_conductance_z.getCell(cell),                     cell + glm::uvec3(0,0,1));
        if (cell.z > 0)            addFace(m_conductance_z.getCell(cell - glm::uvec3(0,0,1)), cell - glm::uvec3(0,0,1));

        m_solver_A.coeffRef(cell_index, cell_index) = weight_sum;

        const bool has_equation = weight_sum > 0.f;
        const glm::vec3 div = m_divergence.getCell(cell);
        m_solver_b[cell_index] = has_equation ? -m_world_cell_size.x / p_delta_time * (div.x + div.y + div.z) : 0.f;
        if (not has_equation) m_solver_x[cell_index] = 0.f;
    });


    // Eigen::ConjugateGradient<Eigen::SparseMatrix<float>, Eigen::Lower | Eigen::Upper, Eigen::IncompleteCholesky<float>> cg;
    m_solver.setMaxIterations(30);
    m_solver.compute(m_solver_A);
    m_solver_x = m_solver.solveWithGuess(m_solver_b, m_solver_x);

    for (size_t i = 0 ; i < n ; i++) {
        m_pressure.setCell(i, m_solver_x[i]);
    }
}
//      ___ _           _
//     | _ \ |_ _  _ __(_)__ ___
//     |  _/ ' \ || (_-< / _(_-<
//     |_| |_||_\_, /__/_\__/__/
//              |__/

void FluidGrid::fillSolidCells() {
    m_density.forEachCell([&](const glm::uvec3 & cell, float & density){
        if (not isCellSolid(cell)) return;

        float total = 0.f;
        total += m_density.getCellOrElse(glm::ivec3(cell) + glm::ivec3(1, 0, 0), 0.f);
        total += m_density.getCellOrElse(glm::ivec3(cell) - glm::ivec3(1, 0, 0), 0.f);
        total += m_density.getCellOrElse(glm::ivec3(cell) + glm::ivec3(0, 1, 0), 0.f);
        total += m_density.getCellOrElse(glm::ivec3(cell) - glm::ivec3(0, 1, 0), 0.f);
        total += m_density.getCellOrElse(glm::ivec3(cell) + glm::ivec3(0, 0, 1), 0.f);
        total += m_density.getCellOrElse(glm::ivec3(cell) - glm::ivec3(0, 0, 1), 0.f);
        
        uint8_t neighbor_count = m_neighbor_count.getCell(cell);

        density = neighbor_count == 0 ? 0.f : total / float(neighbor_count);
    });
}

void FluidGrid::integrateVelocity(const float p_delta_time) {
    // printf("integrate\n");
    // printf("[INTEGRATE] vel before integration : (%f, %f, %f)\n", m_velocity_x.getCell(glm::uvec3(1, 31, 1)), m_velocity_y.getCell(glm::uvec3(1, 31, 1)), m_velocity_z.getCell(glm::uvec3(1, 31, 1)));
    m_velocity_y.forEachCell(
        [p_delta_time](float & vel_y){
            float acceleration = 0.f;  // in m.s-2
            acceleration += GRAVITY;
            vel_y += acceleration * p_delta_time;
        }
    );
    // printf("[INTEGRATE] vel after  integration : (%f, %f, %f)\n", m_velocity_x.getCell(glm::uvec3(1, 31, 1)), m_velocity_y.getCell(glm::uvec3(1, 31, 1)), m_velocity_z.getCell(glm::uvec3(1, 31, 1)));
}

void FluidGrid::projection(const float p_delta_time) {
    // printf("[PROJECT] vel before projection : (%f, %f, %f)\n", m_velocity_x.getCell(glm::uvec3(1, 31, 1)), m_velocity_y.getCell(glm::uvec3(1, 31, 1)), m_velocity_z.getCell(glm::uvec3(1, 31, 1)));
    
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

    // printf("[PROJECT] vel after  projection : (%f, %f, %f)\n", m_velocity_x.getCell(glm::uvec3(1, 31, 1)), m_velocity_y.getCell(glm::uvec3(1, 31, 1)), m_velocity_z.getCell(glm::uvec3(1, 31, 1)));
}


void FluidGrid::update(const float p_delta_time) {
    // printf("[UPDATE]\n");
    advection(p_delta_time);
    integrateVelocity(p_delta_time);
    projection(p_delta_time);
    endStep();
}