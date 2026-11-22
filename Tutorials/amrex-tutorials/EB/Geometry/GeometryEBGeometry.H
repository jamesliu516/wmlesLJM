#ifndef GEOMETRY_EBGEOMETRY_H_
#define GEOMETRY_EBGEOMETRY_H_

#include <AMReX_Geometry.H>
#include <AMReX_REAL.H>
#include <AMReX_Vector.H>

#include <string>

// Build the EB2 index space from an EBGeometry TriMeshSDF (BVH-accelerated
// signed-distance function) instead of AMReX's own STL reader.
//
// stl_file   : mesh file (.stl, .ply, .vtk or .obj)
// stl_scale  : the same scale that eb2.stl_scale applies
// stl_center : the same shift that eb2.stl_center applies
//
// Selected at run time with  geometry.stl_backend = ebgeometry .
void initialize_EB2_ebgeometry (const amrex::Geometry& geom,
                                int required_level,
                                int max_level,
                                const std::string& stl_file,
                                amrex::Real stl_scale,
                                const amrex::Vector<amrex::Real>& stl_center);

#endif
