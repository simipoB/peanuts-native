# Adreno (Snapdragon) GPUs and their drivers

What the Vulkan replay (`dm/gfx/vk_android`) needs from an Adreno GPU, what it already does about each Adreno driver, and what is still open. Every
switch keys on what the driver reports (`driverID`, `driverVersion`, features, limits), never on a phone or GPU name (AGENTS.md). Status of
2026-12-09; the per-driver defaults themselves are listed in [android/README.md](../../android/README.md#custom-gpu-drivers) and `vka_auto.h`.

## The drivers

| Driver | `driverID` | How the host tells it | Notes |
|---|---|---|---|
| Qualcomm's own, before 512.800 (Adreno 6xx, 7xx phones on older Android) | 8 | `V.qcom_old`: `driverVersion` 512.x with x < 800 | the most workarounds (below) |
| Qualcomm's own, 512.800 and later (Adreno 830 on 800.x, Adreno 840 on 842.x) | 8 | `driverID` 8, not `qcom_old` | the tested phone is an Adreno 840 on 842.44 |
| Turnip (Mesa), a custom driver through libadrenotools | 18 | `driverID` 18 | Adreno 6xx and later; Vulkan 1.3 or 1.4 |

Older Adreno 6xx phones often report Vulkan 1.1 on Qualcomm's own driver. The replay needs 1.3 (`vka_dev.c` stops), so those phones need
Turnip: the readiness check says so on its Vulkan 1.3 failure when the driver is Qualcomm's (`Readiness.adrenoApiHint`).

## What the host uses, by Adreno driver

"In host": the host checks it and has a fallback, or keys a default on the driver. "Gap": a known problem with no handling. "Unknown": not
measured on that driver here.

| Feature or limit | Qualcomm < 512.800 | Qualcomm 512.800+ | Turnip | Status |
|---|---|---|---|---|
| Vulkan 1.3, timeline semaphores, dynamic rendering | 1.1 on many 6xx | yes | yes | in host: required; readiness names Turnip |
| Extended dynamic state 1 and 2 (core 1.3) | dynamic filter off (`DM_VK_DYN_FILTER=0`) | yes | yes | in host |
| Extended dynamic state 3 | not used | not used | not used | not needed |
| Vertex input dynamic state | broken (spiked skinned meshes): off | yes | yes | in host (`DM_VK_VIN_DYN=0` auto) |
| Push descriptors | broken in passes for some games: off per profile (`push_desc_qcom_old off`) | yes | yes | in host, per profile; the driver bug's trigger is open |
| Depth / stencil state across passes | lost at a new pass | unknown | fine | in host: set again at each pass (`DM_VK_DS_PASS`) |
| Update-after-bind descriptor arrays | yes | yes | yes | in host: required; table sizes from the limits |
| `VK_EXT_custom_border_color` | unknown | listed | listed | not used: border colours are the three fixed ones (`vka_tex.c`) |
| robustness2 null descriptors | unknown | yes | yes | in host (`V.null_desc`) |
| Dual-source blend, logic op, depth clamp | reported | yes | yes | in host: each checked (`V.dual_src`, `V.logic_op`, `V.depth_clamp`) |
| Geometry and tessellation shaders | reported | yes | yes | in host: shaders refused and draws skipped without them |
| Mesh shaders (NVN2) | no | 840: yes, draws foliage wrong | no on 6xx/7xx | in host: compute path on Qualcomm (`DM_VK_MESH=0` auto) |
| 8- / 16-bit storage, `shaderInt16` | unknown | yes | yes | taken from the device by the shader side |
| `shaderFloat64` | no | no | no | readiness reports it; the shader chain must not need it |
| Transform feedback | unknown | listed | listed | in host (`V.xfb`, `DM_VK_XFB`) |
| Graphics pipeline libraries | unknown | listed | listed | in host (`V.gpl` needs fast linking) |
| Pipeline cache and prewarm | prewarm off (`DM_VK_PREWARM=0` auto) | yes | yes | in host |
| BCn textures | reported on 6xx and later | yes | yes | in host: a format without support is refused and named (`[RED] NVN format … has no Vulkan format`); no CPU decode |
| ASTC LDR | yes | yes | yes | in host |
| D24 depth | reported | yes | yes | in host: D32 when D24 is no attachment format (`vka_tex.c`) |
| MSAA sample counts | 1, 2, 4 | 1, 2, 4 | 1, 2, 4 | fixed 2026-12-09: an 8x NVN target is made at 4x (`vka_tex.c` `img_create`) |
| Sample-rate shading | unknown | unknown | unknown | unknown: NVN's `SetSampleShading` is not followed (the main tree's NVN feature list) |
| Conservative rasterization | unknown | unknown | not exposed | gap: NVN's setters are ignored on every driver |
| Depth bounds test | no (`depthBounds` 0) | unknown | yes | gap: always off; NVN's `SetDepthBounds` is unimplemented |
| `maxComputeSharedMemorySize` | 32 KiB | 32 KiB | 32 KiB | in host: shaders that need more are refused and listed by readiness |
| Push constants | 128 bytes | 128+ | 128+ | in host: every range the host makes is 128 bytes or less |
| Texel buffer elements, storage / uniform range | per device | per device | per device | in host: clamped to the limits (`vka_draw.c`) |
| Subgroup size | 64 or 128 | 64 | 64 / 128 | in host: pinned to 64 on Turnip where it can |
| GPU clock floor | `VK_QCOM_queue_perf_hint` or KGSL | same | ADPF | in host |

## Fixed on 2026-12-09 (branch adreno-wide, not run on a device)

- An 8-sample NVN render target is made at the largest count the format takes (4 on every Adreno driver) instead of an invalid image.
- Turnip is `driverID` 18 in the launcher (`Readiness.driverWord`, `Recommend.glFacts` had 13, which is llvmpipe): the driver chip now reads
  "Turnip x.y.z", and Mesa-on-Adreno stand-in facts match the profiles' `driver.id=18` rows.
- The readiness failure for Vulkan below 1.3 on Qualcomm's own driver names Turnip.
- NVN's discards begin the next pass over the discarded target with `LOAD_OP_DONT_CARE` (`DM_VK_DISCARD`, default on for Qualcomm and
  Turnip): docs/reference/rendering.md, "Discarded targets loaded into tile memory". The load side only; the store side is proposal 1.
- `DM_VK_UBWC_KEEP=1` (opt-in, default 0): render targets with NVN's image flag get storage use only at their first shader image binding, so
  the others keep UBWC (docs/reference/rendering.md, "Storage use that turns off a render target's compression"). Needs a device A/B before it is a default.

## Audited 2026-12-09: already fine

- **Format lists:** colour images take a tight `VkImageFormatListCreateInfo` (own format, its sRGB / raw twin, learned view formats), never a bare
  `MUTABLE_FORMAT` (`DM_VK_UBWC`, default 1), so Qualcomm and Turnip keep UBWC on them.
- **Clears at a pass's start** open the pass with `LOAD_OP_CLEAR` (`vka_draw.c` pending clears), not `vkCmdClearAttachments`.
- **Thread placement** (`nxlaunch.c` `pinThreads`): clusters by each core's top clock; the replay thread on the top cores, the encoder and the game on
  cores at 75 % of it or more, never on small cores. On an 8 Elite (2 x 4.32 + 6 x 3.53 GHz) and an 8 Elite Gen 5 (2 x 4.6 + 6 x 3.62) that is
  2 prime / 6 performance; no SoC names.
- **GPU clock floor:** aims at the active frame cap's period (`vka_cap_period_clamp`), so a game capped at 30 does not pay for 60 fps headroom; on
  Qualcomm's driver the floor is the queue hint, applied with each submission. Since 2026-12-09 (branch thermal) it follows the frame on
  Qualcomm 512.800+ (`DM_VK_GPU_FLOOR_AUTO`) and aims at the period a fixed game holds (`DM_VK_GPU_FLOOR_FIXED`); see the thermal section.
- **8-bit indices** (`indexTypeUint8`, `V.idx8`; widened on the CPU without it), **graphics pipeline libraries** (`V.gpl`) and
  **attachment feedback loops** (`VK_EXT_attachment_feedback_loop_layout`, `vka_dloop.h`) are already used where the driver has them.

## Proposals (need a device to prove)

1. **Discards at a pass's end as `STORE_OP_DONT_CARE`.** The load side is done (above). On an Adreno a depth buffer the game discards at the
   end of a pass is still written from tile memory to RAM. Ending that pass's attachment with `STORE_OP_DONT_CARE` needs the encoder
   (`vka_enc.c`) to hold the pass's begin in its ring until the pass ends (it now runs it at once) and every host-side split of a pass
   (chunks, timestamps, game barriers) to store again; that would save the store on every Adreno. Risk: a game that discards and then reads the attachment anyway looks right on the Switch and would
   not here; gate it behind a switch, measure on the S25+ (Adreno 830) and the Thor (Adreno 740).
2. **Find the push descriptor trigger on Qualcomm before 512.800** (docs/reference/rendering.md, "Push descriptors corrupt deferred UBO
   updates"), so every game keeps push descriptors there instead of the per-profile switch that costs ~45 % replay CPU when off.
3. **Depth bounds and conservative rasterization** where the driver has them (`depthBounds`, `VK_EXT_conservative_rasterization`): both need
   a new pipeline key field, so they change the prewarm and pipeline cache formats; check which Adreno drivers expose them first (readiness
   facts from the S25+ and an Adreno 7xx phone).
4. **MSAA resolved in the pass** (`pResolveAttachments` / a resolve attachment) instead of `vkCmdResolveImage` after it, and transient
   (lazily allocated) MSAA images: like proposal 1, Vulkan fixes the resolve at the pass's begin while NVN's `Downsample` comes after its draws,
   so it needs the encoder to hold the begin. Few Switch games draw multisampled.
5. **FP16 relaxed precision** (`shaderFloat16`, `RelaxedPrecision`): Adreno runs half floats at twice the rate; a shader-chain change
   (`DMSH_VK_CHAIN`), not done here.
6. **Rasterization-order attachment access** (`VK_EXT_rasterization_order_attachment_access`) or `VK_KHR_dynamic_rendering_local_read` for
   shaders that read their own target: not used; the host's feedback loops take `VK_EXT_attachment_feedback_loop_layout`.
7. **A Vulkan 1.1 / 1.2 path for older Adreno 6xx system drivers** is not proposed: dynamic rendering and timeline semaphores are used
   throughout, and Turnip covers those GPUs.
