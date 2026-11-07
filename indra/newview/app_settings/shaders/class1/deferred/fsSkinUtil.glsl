uniform float fs_skin_bakes_only;   // 1: only faces showing an avatar bake are marked (FSRenderSkinBakesOnly)
    // With only bake faces marked, the material is the body mesh's own, the same for the skin and for
    // clothing baked into it, so it tells nothing apart there; it only stepped the weight (and the
    // scattering) at the edge between two body faces of different gloss. The tone test still applies.
    material = fs_skin_bakes_only > 0.5 ? 1.0 : fsSkinMaterial(surface, spec, env);
