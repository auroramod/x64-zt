# BO3 (T7) to MWR (H1): open issues

Remove a row when its fix is seen in the game. "Reported" rows come from the 25 to 27 December handover and were not measured again.

| Issue | Where | State |
|---|---|---|
| Capture the Flag and Kill Confirmed have no result | Shoot House | Not tested: the 27 Dec run was closed from outside before these modes started. Six other modes passed |
| Smoke up to 13.6 times too bright | Evac | Fixed in code, not seen in the game |
| The garage lamp is green and has a hard beam edge | Nuk3town | Reported |
| Lounge lights of the orange house | Nuk3town | Fixed in code, no picture |
| Dark band on wrapped boxes, ball lamp brightness | Chinatown | Needs BO3 pictures |
| Two brushes have no closed hull | Chinatown | Reported |
| The edge check of cone images compares wrongly, some lamps get a round cone | All maps | Reported |
| Model pool: Splash peaked at 4288 of 4352 | Splash | Measure again |
| Crash "TOO MANY ANIMATED BONES" | Evac, older build | Needs two clean 600 s matches |
| No usable frame rate numbers | All maps | Open |
| The game sometimes stays in the main menu after a start | Client | Cause unknown |
| Maps built before round 5 need a rebuild | apartments, ethiopia, metro, nuketown_x, redwood_ice, sector, waterpark, mountain | Open |

## Not a converter fault

- Shoot House places `fx_fol_leaves_vine_dead_fall_lng_line_100`. The BO3 map zone holds only `fx_fol_leaves_vine_dead_fall_lng_line`, so the converter has nothing to convert for that one place.

## Parts that stay from MWR

The converter takes the BO3 data for these parts, but the MWR engine needs its own outer part.

| Part | From BO3 | From MWR | Reason |
|---|---|---|---|
| Sprite effects | Textures, colors, blend, animation, pixel shader math | Technique list and vertex program | The MWR particle code fills its own vertex layout |
| Invisible shadow casters | Mesh, flags | Techset `wc_shadowcaster` | The pass writes depth only. The MWR world vertex layout decides the shader |
| Broken glass | Pane, textures, break effects, sounds | Physics preset `glass_chunk` | `GlassDef` of BO3 has no physics preset |
| Scope reticles | Reticle image, color, size | Techset `m_reflexsight_hss` | The MWR scope pass has its own constants |

A glass pane without a BO3 effect breaks with a stock MWR effect. A null effect crashes the game (0x1402F9EE0). The log names each case.
