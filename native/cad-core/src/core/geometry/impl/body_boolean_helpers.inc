std::optional<ParsedEdgeId> parse_edge_id(const std::string& id) {
  const std::string separator = ":edge:";
  const auto pos = id.find(separator);
  if (pos == std::string::npos) {
    return std::nullopt;
  }
  ParsedEdgeId parsed{};
  parsed.body_id = id.substr(0, pos);
  try {
    size_t consumed = 0;
    const std::string suffix = id.substr(pos + separator.size());
    parsed.index = std::stoi(suffix, &consumed);
    if (consumed != suffix.size() || parsed.index < 0) {
      return std::nullopt;
    }
  } catch (const std::exception&) {
    return std::nullopt;
  }
  return parsed;
}

TopoDS_Shape unify_same_domain(const TopoDS_Shape& shape,
                              bool unify_faces = true) {
  if (shape.IsNull()) {
    return shape;
  }
  try {
    ShapeUpgrade_UnifySameDomain unify(shape,
                                       /*UnifyEdges=*/true,
                                       /*UnifyFaces=*/unify_faces,
                                       /*ConcatBSplines=*/false);
    // The default sameness test is the bare kernel confusion (1e-7): two
    // cylinders that the boolean rebuilt with their own parameter placement -
    // the plate's bore and the body's hole, exactly coaxial and equal in radius -
    // stay separate faces and show as a seam line across the hole, with the
    // shading breaking along it. A sub-micron linear and ~0.06 deg angular
    // tolerance merges them without touching genuinely distinct geometry.
    unify.SetLinearTolerance(1.0e-4);
    unify.SetAngularTolerance(1.0e-3);
    unify.Build();
    const TopoDS_Shape unified = unify.Shape();
    if (!unified.IsNull()) {
      return unified;
    }
  } catch (const std::exception&) {
  }
  return shape;
}

// ── Reading what a boolean did ──────────────────────────────────────────
//
// A boolean is applied first and judged afterwards: whether a Cut removed
// material, and whether a Join really joined, are facts about the RESULT. They
// used to be guessed beforehand from a Common, which could not tell a cylinder
// cutting a bore of its own radius (boxes overlap, material does not) from a
// tool that meets the body, and so both let a floating lump through and refused
// real cuts.

int boolean_solid_count(const TopoDS_Shape& shape) {
  if (shape.IsNull()) {
    return 0;
  }
  int count = 0;
  for (TopExp_Explorer explorer(shape, TopAbs_SOLID); explorer.More();
       explorer.Next()) {
    ++count;
  }
  return count;
}

double boolean_volume(const TopoDS_Shape& shape) {
  if (shape.IsNull()) {
    return 0.0;
  }
  GProp_GProps properties;
  BRepGProp::VolumeProperties(shape, properties);
  return std::abs(properties.Mass());
}

// Whether the boolean changed the body's volume at all: false means it removed
// (or added) no material. Relative, because the kernel recomputes the same
// body's volume to slightly different floating-point noise on every rebuild;
// 1e-6 of 35 000 mm3 is 0.035 mm3, well under anything a user can see.
bool boolean_changed_volume(const TopoDS_Shape& before,
                            const TopoDS_Shape& after) {
  const double a = boolean_volume(before);
  const double b = boolean_volume(after);
  constexpr double kRelative = 1.0e-6;
  return std::abs(a - b) >
         kRelative * std::max({std::abs(a), std::abs(b), 1.0});
}

// Whether the tool could cover `body` at all: the body's box lies inside the
// tool's box, grown by a hair. A cut that leaves nothing of a body its tool
// cannot possibly cover is a FAILED boolean, not an empty result - and deleting
// the user's part because the kernel lost it is the worst thing this file can
// do. Same rule as SolidCraft's tools_may_cover (#15700 there).
bool boolean_tools_may_cover(const TopoDS_Shape& body,
                             const TopoDS_Shape& tool) {
  if (body.IsNull() || tool.IsNull()) {
    return false;
  }
  Bnd_Box body_box;
  BRepBndLib::Add(body, body_box);
  if (body_box.IsVoid()) {
    return true;  // nothing to lose
  }
  Bnd_Box tool_box;
  BRepBndLib::Add(tool, tool_box);
  if (tool_box.IsVoid()) {
    return false;
  }
  double bx1 = 0.0, by1 = 0.0, bz1 = 0.0, bx2 = 0.0, by2 = 0.0, bz2 = 0.0;
  body_box.Get(bx1, by1, bz1, bx2, by2, bz2);
  double tx1 = 0.0, ty1 = 0.0, tz1 = 0.0, tx2 = 0.0, ty2 = 0.0, tz2 = 0.0;
  tool_box.Get(tx1, ty1, tz1, tx2, ty2, tz2);
  // 1 um of slack: a body's box already carries its own tolerances, and a cut
  // that stops exactly at the body's face still removes all of it.
  constexpr double kSlack = 1.0e-3;
  return tx1 - kSlack <= bx1 && ty1 - kSlack <= by1 && tz1 - kSlack <= bz1 &&
         tx2 + kSlack >= bx2 && ty2 + kSlack >= by2 && tz2 + kSlack >= bz2;
}