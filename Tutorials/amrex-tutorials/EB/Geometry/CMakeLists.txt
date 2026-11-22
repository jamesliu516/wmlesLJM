amrex_tutorial_add(Geometry SOURCES main.cpp GeometryLevel.cpp GeometryBld.cpp
                   GeometryEBGeometry.cpp
                   INPUTS inputs octahedron.stl tangaroa.stl tangaroa_scaled.stl
                   REQUIRES EB DIMS 3)

# Optional EBGeometry backend:  geometry.stl_backend = ebgeometry  builds the EB
# from an EBGeometry TriMeshSDF (BVH-accelerated signed distance) instead of
# AMReX's own STL reader.  Point GEOMETRY_EBGEOMETRY_DIR at the EBGeometry source
# tree (the directory that contains EBGeometry.hpp).
set(GEOMETRY_EBGEOMETRY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../EBGeometry"
    CACHE PATH "EBGeometry source tree (contains EBGeometry.hpp)")

if (TARGET EB_Geometry)
    if (EXISTS "${GEOMETRY_EBGEOMETRY_DIR}/EBGeometry.hpp")
        message(STATUS "EB_Geometry: EBGeometry backend enabled (${GEOMETRY_EBGEOMETRY_DIR})")
        target_include_directories(EB_Geometry PRIVATE "${GEOMETRY_EBGEOMETRY_DIR}")
        target_compile_definitions(EB_Geometry PRIVATE GEOMETRY_USE_EBGEOMETRY)
    else()
        message(STATUS "EB_Geometry: EBGeometry not found (set -DGEOMETRY_EBGEOMETRY_DIR=...); "
                       "geometry.stl_backend = ebgeometry will abort at run time")
    endif()
endif()
