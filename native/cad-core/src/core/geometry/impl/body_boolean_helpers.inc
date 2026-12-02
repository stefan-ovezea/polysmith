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
