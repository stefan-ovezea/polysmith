#pragma once

#include <string>

#include <TopoDS_Shape.hxx>

#include "core/document/body_feature_types.h"

namespace polysmith::core {

// Face budget for the coplanar merge that turns a faceted body into one with
// real faces. It matters for usability, not tidiness: a converted body whose
// faces are individual triangles has no face to sketch on, and merging is what
// turns a flat region into one face. Measured 2.6 s on 36 960 faces (a dense
// organic part), so it runs up to this count and is skipped above it - there the
// body is faceted but still usable for booleans, measure and CAM.
constexpr int kMaxUnifyFaceCount = 50000;

// OCCT's full validity pass is quadratic-ish (2.1 s on 36 960 faces) and on a
// body that size it only confirms what the edge-use gate already established.
// Above this the conversion logs that it skipped the check instead of spending
// seconds on it.
constexpr int kMaxValidityCheckFaces = 10000;

// Reads the STL file referenced by `params` and returns the compound of
// planar triangle faces StlAPI_Reader produces (shared edges, no
// sewing). Returns a null shape when the file is missing, unreadable,
// or malformed — callers treat a null shape as "body absent".
TopoDS_Shape build_mesh_import_shape(const MeshImportFeatureParameters& params);

// `build_mesh_import_shape` for the body compiler: the result is cached per
// `feature_id` and validated against the file's size and write time, so an
// unchanged STL is read and meshed once per session instead of on every
// compile (measured 1.54 s per compile for a 10 480-triangle part, paid by
// every edit while a mesh body sits in the timeline). A changed or missing file
// invalidates the entry, so the dependency walker's "file went away" behaviour
// is unchanged.
TopoDS_Shape build_mesh_import_shape(const std::string& feature_id,
                                     const MeshImportFeatureParameters& params);

// Drops every cached mesh-import shape. The document lifecycle calls this on
// create/load so a restored feature id can never be served a previous
// document's geometry.
void clear_mesh_import_shape_cache();

// What `convert_mesh_to_solid` produced, or why it refused.
struct MeshConversionOutcome {
  // The converted solid; null exactly when `failure` is not empty.
  TopoDS_Shape shape;
  // A user-facing reason for refusing. Empty on success.
  std::string failure;
  // Faces in the source mesh (one per triangle).
  int source_face_count = 0;
  // Faces in the converted body (after the coplanar merge, when it ran).
  int face_count = 0;
  // True when the coplanar merge ran and reduced the face count.
  bool merged = false;
};

// Converts a mesh body into a real solid body. Two tiers, cheapest first:
//
//  1. FACETED (always tried, the Fusion "faceted" mode): the mesh's own
//     topology is copied into the B-rep — one shared TopoDS_Edge per undirected
//     mesh edge, one planar face per triangle — so there is no geometric
//     matching at all. Works on any closed mesh at any size, in time linear in
//     the triangle count. Small results (<= kMaxUnifyFaceCount faces) then get
//     the coplanar merge, which is what turns a box's 12 triangles into 6
//     real faces.
//  2. SEWN (fallback): the OCCT face soup is sewn, used only when the mesh
//     topology cannot close a shell (an open or non-manifold STL).
//
// Returns `failure` only when neither tier produces a solid.
MeshConversionOutcome convert_mesh_to_solid(
    const std::string& feature_id,
    const MeshImportFeatureParameters& params);

}  // namespace polysmith::core
