# SiwaDroid asset pipeline

Host-side, read-only conversion utilities. No commercial game assets are stored here.

Convert a Wavefront OBJ mesh to SiwaMesh v1:

    python tools/asset_pipeline/siwamesh.py input.obj output.sdm
    python -m unittest discover -s tools/asset_pipeline/tests -v

See docs/SIWAMESH_V1.md for the binary layout and validation limits.
