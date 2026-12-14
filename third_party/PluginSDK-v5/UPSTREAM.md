# D2RLoader PluginSDK v5 upstream pin

This directory vendors the header surface required by RuffnecKk Suite
components that use PluginSDK ABI 5 (SDK release 0.5.0). Components that do
not require ABI 5 continue to build against the separately pinned v3 and v4
SDKs.

- Repository: https://github.com/D2RLoader/PluginSDK
- Tag: `v0.5.0`
- Commit: `097a988d0c5324e1981b83aa028abb300a7e02b6`
- License: MIT; see `LICENSE`

The following files are copied byte-for-byte from that tag:

- `include/D2RLPlugin/*.h`
- `cmake/D2RLPluginEmbedConfig.cmake`
- `cmake/D2RLPluginConfigResource.rc.in`
- `LICENSE`

`UPSTREAM-SHA256.txt` records the verified hashes of those copies. The local
`CMakeLists.txt` is a RuffnecKk integration adapter and is not an upstream
PluginSDK file. It exposes the same `D2RLPluginV5::D2RLPluginV5` interface
target and the `d2rlplugin_embed_config` helper without vendoring upstream
examples or tests.

ABI 5 removes the `D2RL_PLUGIN_API_VERSION` macro in favor of
`D2RL_PLUGIN_ABI_VERSION`, and renames the service tables that v4 exposed as
`*V1` types. A plugin built against this directory cannot also include the
v3 or v4 headers.

Copyright (c) 2026 D2RLoader contributors. The vendored upstream files remain
subject to the included MIT license.
