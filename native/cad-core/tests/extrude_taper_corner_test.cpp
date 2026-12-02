// How a taper closes the corners it opens: `corner`.
//
// Reported gap against SolidCraft's `corner`: preserve_curvature (each wall
// continues as itself), tangent (each runs on along its end tangent) or round (an
// arc about the corner). PolySmith tapered through OCCT's draft angle, which
// always mitres, so neither of the other two could be asked for.
//
// The rule is only visible where the offset OPENS a corner - a taper that
// expands. A taper that closes in leaves the offset corner sharp whichever join
// is asked for, so all three come out the same there; the test pins that too,
// because it is the reason a contracting taper cannot tell them apart.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <BRepAdaptor_Curve.hxx>
#include <BRepGProp.hxx>
#include <GeomAbs_CurveType.hxx>
#include <GProp_GProps.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>

#include "core/document/document.h"
#include "core/extrude/extrude_types.h"
#include "core/geometry/body_compiler.h"

namespace {

using polysmith::core::DocumentManager;
using polysmith::core::DocumentState;
using polysmith::core::ExtrudeFeatureParameters;

int failures = 0;

bool expect(bool condition, const std::string& message) {
  std::cout << (condition ? "  ok   " : "  FAIL ") << message << "\n";
  if (!condition) {
    ++failures;
  }
  return condition;
}

std::vector<std::string> last_sketch_profiles(const DocumentState& document) {
  std::vector<std::string> ids;
  for (const auto& feature : document.feature_history) {
    if (!feature.sketch_parameters.has_value()) {
      continue;
    }
    ids.clear();
    for (const auto& profile : feature.sketch_parameters->profiles) {
      ids.push_back(profile.id);
    }
  }
  return ids;
}

struct Wall {
  double volume = 0.0;
  int arcs = 0;
};

// A 40 x 40 square extruded 20 mm with `taper` degrees. A positive angle closes
// the far end in; a negative one opens it out.
Wall tapered_square(const std::string& corner, double taper) {
  DocumentManager manager;
  manager.create_document();
  DocumentState document = manager.start_sketch_on_plane("ref-plane-xy");
  document = manager.add_sketch_rectangle(0.0, 0.0, 40.0, 40.0);
  const std::vector<std::string> profiles = last_sketch_profiles(document);

  ExtrudeFeatureParameters parameters{};
  parameters.depth = 20.0;
  parameters.side1.distance = 20.0;
  parameters.side1.taper_angle_degrees = taper;
  parameters.taper_corner = corner;
  document = manager.extrude_profiles(profiles, 20.0, "new_body", std::nullopt,
                                      parameters);

  Wall wall;
  for (const auto& body : polysmith::core::compile_bodies(document).bodies) {
    if (body.shape.IsNull()) {
      continue;
    }
    GProp_GProps properties;
    BRepGProp::VolumeProperties(body.shape, properties);
    wall.volume += std::abs(properties.Mass());
    for (TopExp_Explorer edge(body.shape, TopAbs_EDGE); edge.More();
         edge.Next()) {
      try {
        BRepAdaptor_Curve curve(TopoDS::Edge(edge.Current()));
        if (curve.GetType() == GeomAbs_Circle ||
            curve.GetType() == GeomAbs_BSplineCurve) {
          ++wall.arcs;
        }
      } catch (const std::exception&) {
        continue;
      }
    }
  }
  return wall;
}

}  // namespace

int main() {
  std::cout << "taper corners\n";

  const Wall straight = tapered_square("preserve_curvature", 0.0);
  expect(std::abs(straight.volume - 32000.0) < 1.0,
         "fixture: no taper is the 40 x 40 x 20 block (" +
             std::to_string(straight.volume) + ")");

  // A taper that OPENS the far end: the corners are where the rule shows.
  const Wall open_mitre = tapered_square("preserve_curvature", -10.0);
  expect(open_mitre.volume > 32000.0,
         "an opening taper adds material (" + std::to_string(open_mitre.volume) +
             ")");
  expect(open_mitre.arcs == 0,
         "preserve_curvature keeps square corners (" +
             std::to_string(open_mitre.arcs) + " arc edges)");

  const Wall open_round = tapered_square("round", -10.0);
  expect(open_round.arcs > 0,
         "round leaves an arc at each corner (" +
             std::to_string(open_round.arcs) + " arc edges)");
  expect(open_round.volume < open_mitre.volume,
         "and cuts the corner off, so it carries less material (" +
             std::to_string(open_round.volume) + " < " +
             std::to_string(open_mitre.volume) + ")");

  const Wall open_tangent = tapered_square("tangent", -10.0);
  expect(std::abs(open_tangent.volume - open_mitre.volume) > 1.0 ||
             open_tangent.arcs != open_mitre.arcs,
         "tangent is a treatment of its own (" +
             std::to_string(open_tangent.volume) + " mm3, " +
             std::to_string(open_tangent.arcs) + " arc edges)");

  // A taper that CLOSES the far end: the offset corner is already sharp there,
  // so the rule cannot show. Pinned because it is why a contracting taper looks
  // unchanged whichever corner is asked for.
  const Wall closed_mitre = tapered_square("preserve_curvature", 10.0);
  const Wall closed_round = tapered_square("round", 10.0);
  expect(std::abs(closed_round.volume - closed_mitre.volume) < 1.0,
         "a closing taper is the same either way (" +
             std::to_string(closed_round.volume) + " vs " +
             std::to_string(closed_mitre.volume) + ")");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
