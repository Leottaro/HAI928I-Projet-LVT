#pragma once
#include <FluidGrid.hpp>

class EulerianFluidGrid: public FluidGrid {

private:
    float m_target_water;

protected:
    virtual void afterPreset();

    // Advect one specific grid
    GridBase<float> advect(const GridBase<float> & p_field, const float p_delta_time, const glm::vec3 & p_offset, const bool clamp) const;

    virtual void advection(const float p_delta_time);
    virtual void integrateVelocity(const float p_delta_time);
    virtual void endStep();

public:
    EulerianFluidGrid(const glm::uvec3 & p_size);

};