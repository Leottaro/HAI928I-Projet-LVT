#pragma once

#include "glm/ext/vector_int3.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <qvector3d.h>
#include <vector>

#include <QVector3D>

// Linear interpolation from p_from to p_to
template <typename T>
T lerp(const T & p_from, const T & p_to, const float p_weight) {
    return p_from + p_weight * (p_to - p_from);
}

template<typename CellData>
class GridBase {
protected:
    glm::uvec3 m_size;             // The dimensions of the grid
    std::vector<CellData> m_data;  // The raw data vector

public:
    //       ___             _               _
    //      / __|___ _ _  __| |_ _ _ _  _ __| |_ ___ _ _ ___
    //     | (__/ _ \ ' \(_-<  _| '_| || / _|  _/ _ \ '_(_-<
    //      \___\___/_||_/__/\__|_|  \_,_\__|\__\___/_| /__/
    //

    GridBase(const glm::uvec3& p_size, const CellData& p_default = CellData{}):
        m_size(p_size),
        m_data(p_size.x * p_size.y * p_size.z, p_default)
    {}

    //      ____   ___         _
    //     |_  /  / _ \ _ _ __| |___ _ _
    //      / /  | (_) | '_/ _` / -_) '_|
    //     /___|  \___/|_| \__,_\___|_|
    //

    // Convert a cell position as a uvec3 to its index in the stored m_data vector
    inline uint cellPosToIndex(glm::u64vec3 p_cell_pos) const {
        return p_cell_pos.z * m_size.x * m_size.y + p_cell_pos.y * m_size.x + p_cell_pos.x;
    }

    //       ___     _   _                __       ___      _   _
    //      / __|___| |_| |_ ___ _ _ ___ / _|___  / __| ___| |_| |_ ___ _ _ ___
    //     | (_ / -_)  _|  _/ -_) '_(_-< > _|_ _| \__ \/ -_)  _|  _/ -_) '_(_-<
    //      \___\___|\__|\__\___|_| /__/ \_____|  |___/\___|\__|\__\___|_| /__/
    //

    inline const std::vector<CellData> & getDataVector() const {
        return m_data;
    }

    inline std::vector<CellData> & getDataVector() {
        return m_data;
    }

    inline const glm::uvec3& getSize() const {
        return m_size;
    }

    // The number of cells in the grid
    inline size_t getCellCount() const {
        return m_size.x * m_size.y * m_size.z;
    }

    // Get the value of a specific cell
    inline CellData getCell(const glm::uvec3& p_cell_pos) const {
        return m_data[cellPosToIndex(p_cell_pos)];
    }

    inline CellData getCell(size_t p_index) const{
        return m_data[p_index];
    }

    inline void setCell(const size_t p_index, const CellData & p_value) {
        m_data[p_index] = p_value;
    }
    
    inline void setCell(const glm::uvec3 & p_cell, const CellData & p_value) {
        m_data[cellPosToIndex(p_cell)] = p_value;
    }

    // Read a value in a grid, or return a default value if out of bound.
    // Negative coordinates will underflow to MAX_UINT which will always be outside of the grid.
    inline CellData getCellOrElse(const glm::uvec3 & p_cell_pos, const CellData& p_else) const {
        return
            (uint(p_cell_pos.x) >= m_size.x or uint(p_cell_pos.y) >= m_size.y or uint(p_cell_pos.z) >= m_size.z)
        ?
            p_else
        :
            getCell(p_cell_pos)
        ;
    }

    // Get reference to cell
    inline const CellData & getCellRef(const glm::uvec3 & p_cell_pos) const{
        return m_data[cellPosToIndex(p_cell_pos)];
    }

    inline CellData & getCellRef(const glm::uvec3 & p_cell_pos){
        return m_data[cellPosToIndex(p_cell_pos)];
    }

    // inline uint posToIndex(const QVector3D& _pos) const { return cellPosToIndex(posToCellPos(_pos)); }


    //      ___             _   _               _
    //     | __|  _ _ _  __| |_(_)___ _ _  __ _| |
    //     | _| || | ' \/ _|  _| / _ \ ' \/ _` | |
    //     |_| \_,_|_||_\__|\__|_\___/_||_\__,_|_|
    //

    // Some higher order functions, to iterate on each cell, with various signatures.
    //
    // Functions of shape "setEachCell" use the return value of the function to set the value.
    // Functions of shape "forEachCell" take a pointer to the value.

    // function of shape f(cell)
    inline void setEachCell(const std::function<CellData(const glm::uvec3 &)> p_function) {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    m_data[i] = p_function(cell_pos);
                }
            }
        }
    }

    inline void setEachCell(const CellData & p_value) {
        m_data.assign(getCellCount(), p_value);
    }

    // function of shape f(data_ptr)
    inline void forEachCell(const std::function<void(CellData&)>& p_function) {
        for (size_t i = 0; i < getCellCount(); i++)
            p_function(m_data[i]);
    }

    inline void forEachCell(const std::function<void(const CellData&)>& p_function) const {
        for (size_t i = 0; i < getCellCount(); i++)
            p_function(m_data[i]);
    }

    inline void forEachCell(const std::function<void(size_t, CellData&)>& p_function) {
        for (size_t i = 0; i < getCellCount(); i++)
            p_function(i, m_data[i]);
    }

    inline void forEachCell(const std::function<void(const glm::uvec3&, CellData&)>& p_function) {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    p_function(cell_pos, m_data[i]);
                }
            }
        }
    }

    // This function doesn't explore the grid in the order it is stored in, and so causes cache misses.
    // When knowing the position in the grid as a (x, y, z) isn't needed, use the other signature instead
    inline void forEachCell(const std::function<void(size_t, const glm::uvec3&, CellData&)>& p_function) {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    p_function(i, cell_pos, m_data[i]);
                }
            }
        }
    }

    inline void forEachCell(const std::function<void(size_t, const CellData&)>& _f) const {
        for (size_t i = 0; i < getCellCount(); i++)
            _f(i, getCell(i));
    }

    inline void forEachCell(const std::function<void(size_t, const glm::uvec3&, const CellData&)>& _f) const {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    _f(i, cell_pos, getCell(i));
                }
            }
        }
    }
};


float sample(const GridBase<float> & p_field, const glm::vec3 & p_position, const float p_default = 0.f);
void distribute(GridBase<float> & p_field, const glm::vec3 & p_position, const float p_value);
