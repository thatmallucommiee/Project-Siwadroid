# SiwaDroid Oodle-family decoder bridge

This ARM64 static library wraps the MIT-licensed `oozextract` Rust crate
(version 0.5.8) and exposes a narrow C ABI for the native Android runtime.

The input is one complete Oodle block stream, including its block header
(for the observed Egypt LOD samples, the stream starts `8c 0a`). The caller
must allocate exactly the decoded size from the Origins v2 chunk table.
Return values: positive decoded byte count on exact success; -1 invalid
arguments/bounds; -2 output size mismatch; -3 decoder error; -4 decoder panic.

This bridge does not parse Forge archives, decrypt assets, infer geometry, or
bypass game protections. It only decodes caller-supplied compressed bytes.
