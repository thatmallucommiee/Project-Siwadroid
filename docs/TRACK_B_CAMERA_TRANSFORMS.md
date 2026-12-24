# Track B — Camera and transform milestone

This milestone replaces the prototype's hand-written perspective projection in the vertex shader with a CPU-built model/view/projection matrix.

## Implemented
- Column-major 4×4 matrix multiplication matching GLSL matrix layout.
- Perspective projection with aspect-ratio correction and a finite near/far range.
- Look-at view transform.
- Time-based model yaw and subtle pitch motion.
- 64-byte vertex-stage push-constant contract.
- Existing mesh, texture descriptor, indexed draw and depth attachment remain in place.

## Validation boundary
The CI build validates shader compilation, native compilation, packaging and existing asset-pipeline tests. A successful build does not prove visual correctness on every GPU. Device acceptance requires installing the generated ARM64 APK and checking the scene on the POCO X7.

## Not yet implemented
Touch-driven orbit/pan, multiple scene nodes, camera input smoothing, per-object material descriptors, and GPU staging/device-local mesh uploads remain separate milestones.
