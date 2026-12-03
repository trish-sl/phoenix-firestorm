# fsr3gl in the viewer

Vendored copy of `fsr3-opengl` (the OpenGL 4.5/4.6 port of AMD FidelityFX Super Resolution 3.1), taken from its
repository at commit `735da16` (2026-12-03): `include/`, `src/`, `cmake/`, `third_party/` and the documents.
The test harness and tools are left out; `FSR3GL_BUILD_TESTS` is off here.

Licences: the port is MIT (`LICENSE`); the FidelityFX SDK v1.1.4 shaders under `third_party/` are MIT
(`THIRD_PARTY_NOTICES.md`). Keep both with any copy.

Changes go to the `fsr3-opengl` repository first, then are copied here again. The viewer side is
`indra/newview/fsrender/post/fsfsr.cpp` (setting `FSRenderFSR`).
