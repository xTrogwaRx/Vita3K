# GXM depth probe: geometry, W and viewport comparison

Reference: **real PS Vita 1000 (Fat/OLED)**, reported firmware 3.74. Emulator captures: **NVIDIA GeForce RTX 3060**, Linux. This 195-case test includes visible triangle boundaries, varying positive W, out-of-range Z, LESS/GREATER depth tests and full-frame controls.

![Selected triangle cases](selected-cases.png)

Red: probe visible; blue: reference remains. The first three rows reveal progressively larger areas of a triangle through different depth predicates. The final row tests the region above depth 1. Raw 64×64 images are enlarged with nearest-neighbor sampling.

## Full 195-case gallery

Five columns: **PS Vita 1000 / OpenGL depth only / OpenGL fixed / Vulkan depth only / Vulkan fixed**.

**Depth only is an intermediate baseline, not a fully unmodified emulator.** These builds already support unnormalized depth above 1, but lack the window-space X/Y correction and OpenGL viewport-origin correction. This gallery therefore isolates the geometry/origin improvements. For normalized depth before/after, see the [separate 2,828-case range comparison](../gxm-depth-range-probe/README.md).

| Capture | Full-image matches with Vita |
|---|---:|
| OpenGL depth only | 56 / 195 |
| OpenGL fixed | 189 / 195 |
| Vulkan depth only | 167 / 195 |
| Vulkan fixed | 188 / 195 |

All case labels and logged vertex positions are identical between these five datasets. PPM color counts and sampled pixels have been checked against the logs.

All ALWAYS geometry/coverage controls match Vita after the coordinate/origin corrections, including positive non-unit and varying W. OpenGL's stale bottom red row is removed. All 195 sampled grids match on fixed OpenGL; 194 match on fixed Vulkan.

Remaining differences are included, not hidden: cases 176, 178, 180, 187, 189 and 191 each differ in eight pixels in both fixed backends, at strict LESS depth thresholds .25, .5 and .75. Fixed OpenGL and Vulkan are pixel-identical in those six cases. Vulkan case 000 additionally has a black first capture/readback issue. These figures are observed image matches, not a universal conformance score.

- [Cases 000–039](gallery/cases-000-039.md)
- [Cases 040–079](gallery/cases-040-079.md)
- [Cases 080–119](gallery/cases-080-119.md)
- [Cases 120–159](gallery/cases-120-159.md)
- [Cases 160–194](gallery/cases-160-194.md)

## Reproduction and data

- [Raw PPM captures and logs for all five datasets](raw-results.zip)
- [Per-case CSV](cases.csv), [summary JSON](comparison.json), [capture provenance](capture-metadata.json)
- [Test VPK v2](depth-probe-v2.vpk) and [source archive with license/vendor notices](source.zip)
- [Additional depth-range evidence: 2,828 five-column cases](../gxm-depth-range-probe/README.md)

Run the VPK and copy the complete ux0:data/gxm-depth-probe directory after DONE. No new GPU runs were performed to prepare this gallery; it uses the previously validated captures from integrated experimental builds. The final rebased PR-only branch was not run separately.

Positive W=.5,1,2,4 and varying positive W are covered. Negative/zero/extreme W, textured varying interpolation, MSAA and non-Linux emulation remain outside this evidence. Reference firmware is the value reported by the device; homebrew environments may spoof it.

AI assistance: preparation and analysis assisted by OpenAI Codex.
