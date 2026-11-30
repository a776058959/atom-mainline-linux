# MT6875T GPU prerequisite build

## Purpose

Validate the power, clock and regulator topology needed by the MT6875T Mali
GPU without enabling Panfrost or powering the GPU.

The device reports `ro.soc.model=MT6875`. Its vendor GPU selector returns
`segment_id=3`, which selects the MT6875T five-shader-group path. Shared
platform code uses the MT6873-family name.

## Kernel changes

- add the MT6873-family SPMI master clock chain;
- register `mediatek,mt6315-regulator` VGPU on SPMI USID 7;
- add MT6359 `vsram_others`;
- add MFGPLL, `mfg_pll_sel`, `mt6873-mfgcfg` and the BG3D gate;
- expose default-off MFG0 through MFG6 power domains;
- add `mediatek,mt6875-mali` Panfrost data with one regulator and five domains;
- keep the GPU node disabled.

## Validation

```text
validated code commit 1d27f7d
Build Mainline run  46288340611  success
DT Check run        46288285093  success

Image.gz SHA-256    84b3064b406e7bcd9e214a3393a1dfdd51c8c86713127e8c2da5071118757806
DTB SHA-256         e86f3e30d74a39fa7ac03d68f92501e035ba2a447ba3036a005f2089f2f16826
initramfs SHA-256   9776f20c3522ffc6c6dff2d94f4ba7af2e8135c9f014e0b1eed0361071f30562
V90 image SHA-256   a06ebcf9cf283cc6006ab8d9ba76308a8b1d6606e3b661ab7bc4d483c40810b4
```

The full kernel build compiled the MT6315 regulator, SPMI PMIF, MFG clock
provider and Panfrost objects. DT Check and Build Mainline produced the same
DTB. The V90 image passed 32 structural and topology checks.

## Flash state

Only `recovery` was written. Candidate-prefix readback matched the V90 image.

```text
recovery before  06259ce84327d010ec418d8cbf9de6e7c1a5ec1fc6430dc630fcf2b11dad02db
recovery after   17c32f94a2caa90064ebfa791da713dcbf1236913c37e785e7334407b3a36ac5
```

The phone was not rebooted by the flash script.

## V90 hardware result

V90 booted and preserved pstore evidence:

- `10027000.spmi` bound to `spmi-mtk`;
- SPMI client `0-07` bound to `mt6315-regulator`;
- `13fbf000.clock-controller` bound to `clk-mt6873-mfg`;
- VGPU and VSRAM read back as 750000 uV;
- MFG0 through MFG6 all reported `off-0`;
- `13000000.gpu` was absent, proving the disabled GPU node did not probe.

Two provider bugs were observed:

- `spmi_mst_sel` could not be reparented to the TOPCKGEN `f26m_sel` wrapper
  (`-EINVAL`); SPMI only used the bootloader-preselected `clk26m`;
- `mfg_bg3d` was absent because the single-gate descriptor allocated one slot
  while the binding ID was the vendor value 1.

V91 changes the assigned parent to the root `clk26m` clock and uses upstream
provider ID 0 for the BG3D gate while retaining hardware gate shift 0. It also
records regulator `num_users` and the actual `spmi-mtk` driver name. The fix
is committed as `9ace8f5`. Build Mainline run `46352999734` and DT Check run
`46353002769` both succeeded:

```text
Image.gz SHA-256    3f8b7150244409f83fe3402531d1c9508686611c19570e843cb46d2e5bd356fc
DTB SHA-256         22492a61cc5227a99422dccb9e7c5ecae286ab3ef443cba24bfe8ee57f3c42da
initramfs SHA-256   b192061c089ea479ff05755d9dfe8a5171f84896b384951cb42bcfd814d9fcca
V91 image SHA-256   ab43a0be021d3c2554e26705acd8fb33c6ef8d1255baec79059a710a42c7919c
```

The V91 image passed 32 structural/topology checks. It has not been flashed.

## Not yet verified

- V91 flash, boot and corrected clock registration;
- OPP, regulator coupling and real GPU power sequencing;
- enabling the GPU or Panfrost;
- GPU jobs and rendering.
