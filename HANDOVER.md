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
- **Neither converter exists. No code has been written or committed for them.**
- Start from `origin/main`. `origin/develop` has an OLD `iw7_h1` mesh converter.
- Existing code to learn from (copy what you need; one converter must not include another):
  - `iw8_iw7`: reads MW2019 meshes, models, images, materials, maps, anims, weapons.
  - `iw7_h1`: writes H1 meshes, models, images, materials, techsets, maps. It has no weapon converter.
  - `t9_iw8` and `t9_t7`: read Cold War. `t9_t7` also covers weapons, anims, sounds, maps.
- Game readers: `src/games/{iw8,t9,h1}`.

## First task: iw8_h1 meshes
Files: `src/convert/iw8_h1/{converter.cpp,converter.hpp,include.hpp,std_include.*,assets/xsurface.*}`. `src/games.lua` finds converter folders itself.
- From `iw8_iw7/assets/xsurface.cpp`: reading the shared/xpak vertex data, position unpack (21 bits per axis), tangent frame unpack, `pack_unit_vec`.
- From `iw7_h1/assets/xsurface.cpp`: H1 vertex layout, `unknown0` array, `triIndices2`, blend verts (bone index * 64) and `blendVertsTable`, rigid lists (boneOffset * 64), half-float lightmap UVs.
- Subdivision, tension and self visibility have no H1 field.
- Then xmodel (sets `vertexLightingIndex` as a running vertex count over all LODs), images, materials and their native shaders.

## Then: t9_h1
Same rules as iw8_h1: upstream check and native shaders. Do not pick stock H1 techsets as the result (`t9_iw8` does that; do not copy that part). Cold War materials and shaders are very different from H1, so prove one simple opaque material in the game before doing the rest.

## Build and check
- Windows, Visual Studio 2022: `tools\build.bat h1+iw8` (later `h1+t9`), exe in `build/bin/x64/Release`.
- Test one prop first: `dumpasset ... --target h1`, then `buildzone`, `verifyzone`, then look at it in the game. `verifyzone` alone does not prove it looks right.

## Rules
- Plain commit messages, never force push.
- ZoneTool is **public**: converter source only. No game files, private paths or user names.
- Never close a game you did not start.
