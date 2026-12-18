#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/Vec2.hpp"

// A uniform grid for fast "what is near this point?" queries.
//
// The naive way to find food near a creature is to check every food item:
// O(creatures x food) per step, which collapses at a few thousand objects.
// The grid splits the world into square cells. Each step we drop every
// object's index into its cell (O(n)), and a radius query only looks at the
// cells overlapping the search circle. With sensible cell sizes this keeps
// each step close to O(n).
//
// The grid stores only indices into the caller's vector. Callers still do the
// exact distance check, because a cell can contain objects that are in the
// square but outside the circle.
class SpatialGrid {
public:
    SpatialGrid(float worldWidth, float worldHeight, float cellSize)
        : cellSize_(cellSize),
          columns_(std::max(1, static_cast<int>(std::ceil(worldWidth / cellSize)))),
          rows_(std::max(1, static_cast<int>(std::ceil(worldHeight / cellSize)))),
          cells_(static_cast<size_t>(columns_ * rows_)) {}

    // Empty every cell. Clearing a std::vector keeps its memory, so after the
    // first few steps there are no allocations here at all.
    void clear() {
        for (auto& cell : cells_) {
            cell.clear();
        }
    }

    void insert(int index, Vec2 position) {
        cells_[cellIndex(columnOf(position.x), rowOf(position.y))].push_back(index);
    }

    // Calls visit(index) for every object in cells that overlap the circle.
    // The visitor must check the exact distance itself.
    template <typename Visitor>
    void forEachNear(Vec2 center, float radius, Visitor&& visit) const {
        int minColumn = columnOf(center.x - radius);
        int maxColumn = columnOf(center.x + radius);
        int minRow = rowOf(center.y - radius);
        int maxRow = rowOf(center.y + radius);

        for (int row = minRow; row <= maxRow; ++row) {
            for (int column = minColumn; column <= maxColumn; ++column) {
                for (int index : cells_[cellIndex(column, row)]) {
                    visit(index);
                }
            }
        }
    }

private:
    // Positions outside the world are clamped onto the edge cells.
    int columnOf(float x) const {
        return std::clamp(static_cast<int>(x / cellSize_), 0, columns_ - 1);
    }
    int rowOf(float y) const {
        return std::clamp(static_cast<int>(y / cellSize_), 0, rows_ - 1);
    }
    size_t cellIndex(int column, int row) const {
        return static_cast<size_t>(row * columns_ + column);
    }

    float cellSize_;
    int columns_;
    int rows_;
    std::vector<std::vector<int>> cells_;
};
