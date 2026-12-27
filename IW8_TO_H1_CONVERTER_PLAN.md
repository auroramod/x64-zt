# MW2019 (IW8 1.20) -> MWR (H1): direct converter plan

Scope: `src/convert/iw8_h1`. Maps, models, materials, **native shaders**, lighting, collision, entities, effects, scripts, audio. No IW7 or BO3 step. No stock H1 techset swaps as a result. No stubs. Follow `AGENTS.md`.

This is a plan. Nothing in `iw8_h1` is built or tested.

## Targets and game files

Game folders are not in this public repository. Read `GAME_FILES.txt` (a local file of the user) for them.

Do the targets in this order:

1. One static prop with a native shader (the gate for everything else).
2. **Map: Shipment.** Zones `mp_shipment`, `srv_mp_shipment` and `techsets_mp_shipment`. It is small. MWR also has `mp_shipment`, so build the port under another id (for example `mp_shipment_iw8`).
3. **Gun: X16 pistol** (`golf21`), with no attachments first. Port all of it: def, view and world models, every view and third-person anim, anim package, muzzle flash, tracer, shell eject and impact effects, fire and foley sounds, notetracks, rumble, HUD icon and name. View anims need a retarget to the MWR arm rig. Attachment zones are `mp_av_attachment_vm_pi_golf21_*`.

The pistol needs no lightgrid, probes or collision. It is the smaller job, so it can go before the map if money is short.

**Check this first:** the installed MW2019 build is not identified. It has loose `.ff` and `.fp` files in its root folder, with no `Data/` and no `zone/` folder. `AGENTS.md` describes neither layout for this case. Run `inspect` and `verifyzone` on `mp_shipment` before you write converter code.

## 1. What changes compared with a JUP -> IW8 port

| Topic | Source: IW8 1.20 | Target: H1 | Effect on the work |
|---|---|---|---|
| Graphics API | D3D12, DXBC SM 5.0/5.1 | D3D11, DXBC SM 5.0 | No DXIL translator. Rewrite DXBC bindings |
| Lit path | Forward+ (lit slot 34), 69 slots | `techniques[240]`, one technique per light kind (`LIT`, `LIT_DIR`, `LIT_SPOT`, `LIT_OMNI`, `_DFOG`, `INSTANCED_`) | One IW8 lit shader becomes many H1 techniques |
| Vertex fetch | Vertex pulling from buffers | Check H1 vertex declarations (`iw7_h1/assets/techset/decls.cpp`) | New vertex shader per geometry class |
| Probes | One octahedral array image | `reflectionProbes` = one `GfxImage*` per probe | Split and convert each probe |
| Lightgrid | Tetrahedral + 3D volume | `GfxLightGrid` with rows, entries, colors, 3 trees | Rebake values into the H1 grid |
| Collision | Havok 2018.2 | No Havok types in H1 `structs.hpp` | Turn shapes into H1 clip map geometry |
| Samplers | 0..14 | 16 maximum | Share samplers where the state is equal |

## 2. Read these first

| Need | Code |
|---|---|
| Join a source surface shader to the H1 light shader | `src/convert/t7_h1/assets/shader_join.{hpp,cpp}`, `shader_join/` |
| Native H1 techsets from a newer engine | `src/convert/iw7_h1/assets/techset/`, `material/` |
| Probes, lights, spot shadows, lookup tables for H1 | `src/convert/iw7_h1/assets/map_data/` |
| Havok-free collision for H1 | `src/convert/iw7_h1/assets/collision_*` |
| Read IW8 meshes, materials, images, maps, Havok, weapons | `src/convert/iw8_iw7/assets/` |
| DXBC editing and dead code removal | `src/core/formats/dxbc*.{hpp,cpp}` |
| Compare with newer work | `AGENTS.md` and `develop` of https://github.com/auroramod/x64-zt |

One converter must not include another. Code that two converters need goes in `src/core/formats/`; ask before you move it.

## 3. Native shaders

The idea (design, not proven): keep IW8's **surface** math and use H1's **lighting**.

1. Disassemble the IW8 lit pixel shader of one simple opaque material.
2. Find the instructions that produce albedo, normal, gloss, occlusion, emissive and alpha. IW8 lights inside the same shader, so there is no ready-made G-buffer output as in the BO3 case. Cut by data flow back from the light math.
3. Keep that surface slice. Remove the IW8 lights, probes, lightgrid and fog.
4. Splice it into the H1 light shader for each technique, as `shader_join` does.
5. Write an H1 vertex shader that gives the same interpolants. Use the same position math in depth and lit passes.
6. Map each constant buffer row and texture slot by proof from both shaders. Never by index.
7. Run `remove_dead_code`, then check every output binary. Fail loudly on an unknown instruction or binding.
8. SM 5.1 shaders: register space declarations must become SM 5.0. Check that the DXBC library can read them.

Shaders where the math is the look (sky, effects, distortion, screens, water, unlit) are translated whole, with IW8 engine inputs mapped to H1 code constants and textures.

## 4. Subsystems

| Asset | Job | Main risk |
|---|---|---|
| Images | Keep BC data. Normal map is `R=gloss, G=nx, B=ao, A=ny` in IW8; check what the H1 shader reads | Channel order, mip padding, streamed pixels |
| XSurface, XModel | Unpack positions and tangent frames, H1 blend and rigid lists, running `vertexLightingIndex` | H1 16-bit indices, surface splits |
| Materials, techsets | Section 3. State bits, sort key, camera region by stock comparison | Blend and decal order |
| GfxWorld | Surfaces, static models, cells and culling, decals | Sort order against the culling data |
| Lights | All primary lights, intensity calibrated against a shared map | Light count limits |
| Probes, lightmaps, lightgrid | Convert to H1 layouts, calibrate exposure | Brightness scale |
| Vision, grading, fog, sky | H1 `.vision` and colour table | EV units |
| Collision, physics, glass, destructibles | Havok shapes to H1 geometry, contents flags | Missing or wrong flags |
| MapEnts, scripts | Entity string, spawns, triggers; write H1 GSC, do not translate IW8 bytecode | Missing functions |
| Effects, anims, weapons, rumble | Per asset from the IW8 structs to the H1 structs | H1 module and notetrack limits |
| Sound | Decode, write H1 loaded or streamed sounds (see `t7_h1/assets/sound`) | Alias settings |

## 5. Stock answer keys

Use maps that ship in both games before you set any number: `mp_shipment`, then another shared map (`mp_rust`, `mp_crash`: check that both installs have it, and that the geometry matches). They give texture roles, light intensity, exposure, probe brightness, surface flags and contents. Do not tune by eye.

## 6. Phases and gates

| Phase | Work | Gate |
|---|---|---|
| 0 | Scaffold `iw8_h1`, meshes | One static prop: `verifyzone` passes and the shape is right in the game |
| 1 | Shared-map survey | Every conversion constant is written down with its proof |
| 2 | Images, one opaque material with a native shader | It looks right in the game next to IW8, in sun, shadow and a spot light |
| 3 | All lit material features (layers, alpha test, blend, decals, wind, emissive) | No unmapped slot on one full map |
| 4 | World, collision, entities | Walkable map, shots and players collide |
| 5 | Lights, probes, lightgrid, lightmaps, vision | Side by side shots match |
| 6 | Sky, effects, water, scripts, sound | No missing asset in the log |
| 7 | Guns and anims | One gun from each class works |

## 7. Facts and open items

| Fact | Proof |
|---|---|
| H1 `MaterialTechniqueSet` is 0x790 bytes with 240 technique pointers | `structs.hpp` |
| H1 `GfxWorldDraw` keeps one image per reflection probe | `structs.hpp` |
| H1 has 16 samplers | note in `t7_h1/assets/shader_join.hpp` |
| IW8 lit slot 34, normal map channels | from a JUP -> IW8 plan, **not rechecked** |
| `shader_join` produces working H1 map shaders from BO3 | **not checked for this plan**; read the code and test |

Open: H1 vertex inputs for each geometry class; which H1 light shader to join for each technique; SM 5.1 handling; the H1 limits a large IW8 map exceeds.

Addresses: h1-mod runs H1 **1.4**. Use the `h1_1.4` dump for crash addresses (`AGENTS.md` rule 9).

## 8. Do not

- Swap in stock H1 techsets and call it converted.
- Stub a subsystem to make a map load.
- Translate IW8 script bytecode.
- Trust `verifyzone` as proof that something looks right.
