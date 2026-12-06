# GXM depth and window-space validation

Hardware reference: **real PS Vita 1000 (Fat/OLED), firmware 3.74**. Emulator captures: NVIDIA GeForce RTX 3060, Linux. Raw 64×64 RGB captures are enlarged with nearest-neighbor sampling; red means the probe is visible and blue means the reference remains.

## Short comparison

![Geometry and depth examples](extreme-cases.png)

The first three rows use the separate 195-case geometry probe: depth testing reveals small, medium and full areas of a triangle. The last two use the 2,828-case range probe, whose oversized triangle covers the entire image. These rows are labeled because the two probes have separate case numbering. All three columns match pixel-for-pixel in the selected examples.

## Full 2,828-case range comparison

Each image has five columns: **PS Vita 1000 / OpenGL before / OpenGL fixed / Vulkan before / Vulkan fixed**. DF32, viewport translation disabled, W=1, no MSAA; probe depth writes disabled. The two reference modes use a reference draw or a background depth clear.

| Capture | Full-image matches with Vita on identical inputs |
|---|---:|
| OpenGL before | 1,364 / 2,598 |
| OpenGL fixed | 2,598 / 2,598 |
| Vulkan before | 2,066 / 2,598 |
| Vulkan fixed | 2,598 / 2,598 |

**230 cases are excluded**, not passed: the Vita test generated zero where the emulator test generated subnormal values (ldexpf, exponents -149 through -127). Cases 0000–0114 and 1414–1528 therefore have different inputs. In 46 of these, the previous-float calculation also creates a NaN reference (0xffffffff) on Vita. Each affected gallery image is marked and shows the actual input bits.

The Vulkan fix changes 532 images, eliminating all 532 mismatches among identical-input cases. They include Z > 1 and Z=1 compared with a reference slightly above 1. This is measured evidence for the tested DF32 path, not a universal conformance claim.

**Vulkan before is a new controlled capture**, made after the fixed capture, with unnormalized-depth support removed. It is not presented as an original historical run. X/Y and origin fixes remain in that executable; W=1 means the Vulkan coordinate change does not affect this range probe. The VPK is identical between emulator captures. Capture hashes and sanitized provenance are in [capture-metadata.json](capture-metadata.json).

These captures were made using integrated experimental builds before the final renderer PR rebase. They do not claim a runtime test of the final clean PR branch. The range probe does not exercise varying W or MSAA. The separate geometry probe still has six depth-threshold cases with eight differing pixels each in both backends; Vulkan also has a known first black capture. Selected geometry rows above avoid those known differences.

- [Cases 0000–0099](gallery/cases-0000-0099.md)
- [Cases 0100–0199](gallery/cases-0100-0199.md)
- [Cases 0200–0299](gallery/cases-0200-0299.md)
- [Cases 0300–0399](gallery/cases-0300-0399.md)
- [Cases 0400–0499](gallery/cases-0400-0499.md)
- [Cases 0500–0599](gallery/cases-0500-0599.md)
- [Cases 0600–0699](gallery/cases-0600-0699.md)
- [Cases 0700–0799](gallery/cases-0700-0799.md)
- [Cases 0800–0899](gallery/cases-0800-0899.md)
- [Cases 0900–0999](gallery/cases-0900-0999.md)
- [Cases 1000–1099](gallery/cases-1000-1099.md)
- [Cases 1100–1199](gallery/cases-1100-1199.md)
- [Cases 1200–1299](gallery/cases-1200-1299.md)
- [Cases 1300–1399](gallery/cases-1300-1399.md)
- [Cases 1400–1499](gallery/cases-1400-1499.md)
- [Cases 1500–1599](gallery/cases-1500-1599.md)
- [Cases 1600–1699](gallery/cases-1600-1699.md)
- [Cases 1700–1799](gallery/cases-1700-1799.md)
- [Cases 1800–1899](gallery/cases-1800-1899.md)
- [Cases 1900–1999](gallery/cases-1900-1999.md)
- [Cases 2000–2099](gallery/cases-2000-2099.md)
- [Cases 2100–2199](gallery/cases-2100-2199.md)
- [Cases 2200–2299](gallery/cases-2200-2299.md)
- [Cases 2300–2399](gallery/cases-2300-2399.md)
- [Cases 2400–2499](gallery/cases-2400-2499.md)
- [Cases 2500–2599](gallery/cases-2500-2599.md)
- [Cases 2600–2699](gallery/cases-2600-2699.md)
- [Cases 2700–2799](gallery/cases-2700-2799.md)
- [Cases 2800–2827](gallery/cases-2800-2827.md)

## Downloads and reproduction

- [Raw PPM captures and results.txt for all five datasets](raw-results.zip)
- [Per-case comparison CSV](cases.csv) and [summary JSON](comparison.json)
- [Range test VPK](gxm-depth-range-probe.vpk), [source ZIP](gxm-depth-range-probe-source.zip), [source tree](source/)
- [Raw geometry captures and logs](geometry-raw-results.zip)
- [Separate geometry probe v2 VPK](geometry-probe-v2.vpk) and [source](geometry-probe-source.zip)

Install the VPK on Vita/Vita3K, run it to DONE and copy the complete ux0:data/gxm-depth-range-probe directory. The range run produces 2,828 PPMs and results.txt; it took approximately 20 minutes on the reference Vita. No external game assets or firmware are included.

The MIT license and vendor notices are included with the test source. AI assistance: preparation and analysis assisted by OpenAI Codex.
