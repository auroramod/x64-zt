# Handover: direct MW2019 -> H1 and Cold War -> H1 converters (26 Dec 2026)

## Paste this to start
"Read this whole file, then the docs listed under Read first. Build the direct iw8_h1 converter first (meshes, models, materials, images), then t9_h1. Small commits. Tell me what is built, what is tested, and what is not."

## Goal
Direct converters in `sero7k/ZoneTool`: `src/convert/iw8_h1` (MW2019 -> MWR) and `src/convert/t9_h1` (Cold War -> MWR). No IW7 or BO3 step in between. Props and maps matter first; guns later.

## The MW2019 plan
For MW2019 -> H1, follow `IW8_TO_H1_CONVERTER_PLAN.md`. Note that `src/convert/t7_h1` on `main` already joins BO3 shaders to MWR light shaders: study it first.

## Read first
Read these in **both** repos, https://github.com/sero7k/ZoneTool and https://github.com/auroramod/x64-zt (`develop`):
- `AGENTS.md`: rules, proof levels, shader and map porting notes. The upstream copy can be newer than ours, so read both and follow the newer proven facts.
- `CLAUDE.md`, `CONTRIBUTING.md`, `README.md`.
- The recent commit history, for changes that our repo does not have.

## Check upstream first
Look at https://github.com/auroramod/x64-zt (`develop`) for changes that are not on `sero7k/ZoneTool`, before you write anything. On 27 Dec it had 41 commits (tip `31a1713e`) that no branch of ours had, including:
- `3568b7af` iw3/iw4/iw5 -> iw6: maps with native shaders. A close example of native shader conversion.
- `2c364d7e` iw6 -> h1: light, film, sound and destructible fixes for converted maps.
- `8b3534dd` start of an IW8 -> IW9 shader convert.

## Requirement: native shader conversion (both converters)
MW2019 -> H1 and Cold War -> H1 **must both convert the source shaders natively**. Check upstream first for both. Do not swap in stock H1 techsets as the result (`iw8_iw7` does that and is marked TODO; do not copy that part).
- MW2019: AGENTS.md says IW8 1.20 shaders are DXBC (SM 5/5.1). Check the build you read; later builds may differ.
- Cold War: shaders are DXIL (SM 6.x). MWR runs on D3D11, which cannot load DXIL, so each one must be rebuilt as DXBC (read the DXIL, make SM 5.0 code, compile). This is much harder than MW2019. `src/core/formats/dxil.cpp` only reads the constant buffer layout.
- Map each constant buffer and texture slot by proof from both shaders, never by index.
- `iw8_iw7/.../shaders.hpp` has hand-written HLSL only for some cases. It is not a general converter.

## State
- **`iw8_h1` converts models, opaque materials with their own surface shader, and 2D images.** `t9_h1` does not exist.
- **Target 1 is done.** `com_junktire` draws in H1 on `mp_shipment` as a script model: right shape, its own surface shader, no crash. Tested in the game in daylight, next to the stock `afr_junktire`.
- Command: `dumpasset xmodel com_junktire mp_shipment --target h1 -target_path <H1 folder>`, then `buildzone` and `verifyzone`.
- Not tested in the game: a side by side with MW2019, a spot light, full shadow, the lower LODs, a static model of a map.
- Missing: alpha test, blend, decal and emissive materials (they log an error), decal volumes, vertex colors in the surface, surface types, two sided state, collision. A converted model has no collision surfaces and logs a warning.
- Skinned meshes, lightmap coordinates and vertex colors have code, but no asset with them is checked.
- Start from `origin/main`. `origin/develop` has an OLD `iw7_h1` mesh converter.
- Existing code to learn from (copy what you need; one converter must not include another):
  - `iw8_iw7`: reads MW2019 meshes, models, images, materials, maps, anims, weapons.
  - `iw7_h1`: writes H1 meshes, models, images, materials, techsets, maps. It has no weapon converter.
  - `t9_iw8` and `t9_t7`: read Cold War. `t9_t7` also covers weapons, anims, sounds, maps.
- Game readers: `src/games/{iw8,t9,h1}`.

## Facts about the MW2019 build in use
- The zones have file version `0x10C1`. The reader treats that as 1.64+, not 1.20. The plan says 1.20: check each 1.20 fact again.
- The game has loose files in the root folder. The reader supports that without changes.
- `mp_shipment`, `srv_mp_shipment` and `techsets_mp_shipment` pass `verifyzone`.
- 1.64+ streams each vertex attribute apart. Read such meshes with `xmodel_surfs::read_streamed_164`. `iw8_iw7` does not do that.
- The 311 shaders that `techsets_mp_shipment` owns are DXBC SM 5.0. None is SM 5.1 or DXIL.
- The lit technique is slot 0x22, `TECHNIQUE_LIT_FORWARDPLUS_BITMASK`.
- `mp_shipment` only references its materials. `techsets_mp_shipment` owns 922 of them.

## How the surface shader is converted
`assets/surface_shader.cpp` cuts the surface part out of the MW2019 lit pixel shader and feeds it to the H1 light shaders of `mc_l_sm_lmpb_r0c0n0sd0om0_nfwpf`. It finds each value by its math, not by a slot. It throws if a step is missing or if an engine input is left.

| Value | MW2019 lit shader | H1 light shader |
|---|---|---|
| Diffuse | `albedo * (1 - (M - 0.1) / 0.9)`, M is the color alpha with its scale and offset | color map, stored as a square root |
| Specular | `albedo * (M - 0.1) / 0.9 + min(M, 0.1)` | specular map, stored as a square root |
| Gloss | `p = 1 - sqrt(1 - g)`, power `2^(20 p)` | power `2^(16 g)`, so `g = 1.25 p` |
| Occlusion | normal map B, a factor of the sun highlight | occlusion map, squared, a factor of the specular light |
| Normal | x along the tangent, y along the bitangent | x along the bitangent, y along the tangent |

- **The texture slots differ between variants.** The technique arguments give the slot of each material texture index (0 color, 9 normal and gloss, 59 tint mask).
- `constantBufferIndex` of a material is indexed by the technique number (0x22), not by its position in the mask.
- H1 has no size for sRGB formats, so the shader makes sRGB textures linear.
- The H1 `lpo_` light shaders have the texture coordinate in `TEXCOORD1.w` and `TEXCOORD5.w`. The `l_` ones have it in `TEXCOORD0`.
- Control: the converted tire has a mean albedo of 0.039 and a specular color of 0.039. The stock H1 tire has 0.036 and 0.010, so the converted one looks a little lighter.

## Next
1. Survey the lit techsets of `techsets_mp_shipment`: count how many surface shaders the converter takes, and list the reason for each one that it does not.
2. Add the missing material features by count.
3. World, collision and entities of Shipment under the name `mp_shipment_iw8`.

## Then: t9_h1
Same rules as iw8_h1: upstream check and native shaders. Do not pick stock H1 techsets as the result (`t9_iw8` does that; do not copy that part). Cold War materials and shaders are very different from H1, so prove one simple opaque material in the game before doing the rest.

## Build and check
- Windows, Visual Studio 2022: `tools\build.bat h1+iw8` (later `h1+t9`), exe in `build/bin/x64/Release`.
- Test one prop first: `dumpasset ... --target h1`, then `buildzone`, `verifyzone`, then look at it in the game. `verifyzone` alone does not prove it looks right.

## Rules
- Plain commit messages, never force push.
- ZoneTool is **public**: converter source only. No game files, private paths or user names.
- Never close a game you did not start.
