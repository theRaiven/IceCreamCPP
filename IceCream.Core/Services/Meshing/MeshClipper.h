#pragma once

#include "../../Geometry/Meshes/TriangleMesh.h"
#include "../../Expressions/Inequalities/InequalityRegion.h"
#include <optional>
#include <cstddef>

namespace IceCream::Core::Services
{
    struct MeshClipperOptions
    {
        int maxSubdivisionDepth = 4;

        double maxEdgeLength = 0.0;

        size_t maxTriangles = 1000000;
    };

    class MeshClipper
    {
    public:
        // Optional provenance maps each output triangle to its input triangle (e.g. for colors).
        Geometry::TriangleMesh Clip(const Geometry::TriangleMesh& mesh, const Inequalities::InequalityRegion& region,
            const MeshClipperOptions& options = {}, std::vector<size_t>* sourceTriangles = nullptr) const;

        /// <summary>
        /// Замыкает плоский выпуклый контур обрезанной сетки.
        /// </summary>
        std::optional<Geometry::TriangleMesh> TryCapPlanarBoundary(const Geometry::TriangleMesh& mesh, const Inequalities::Inequality& inequality) const;

        /// <summary>
        /// Последовательно обрезает замкнутую сетку плоскостями и строит замыкающие грани.
        /// </summary>
        std::optional<Geometry::TriangleMesh> TryClipClosedPlanar(const Geometry::TriangleMesh& mesh, const Inequalities::InequalityRegion& region) const;
    };
}
