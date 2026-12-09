# v0.3.4 — PWM evidence and preflight

## New direct evidence from F.21/F.35

Reopened the extracted executable sections whose hashes are recorded in [bios-evidence.md](bios-evidence.md). Both Setup modules contain two different HWM helpers. The direct tachometer helper (F.21 0x18000df4c, F.35 0x18000dfb0) performs index selection/read only. A second helper (F.21 0x1800018c4, F.35 0x1800018f0) selects register 0x4e at port 0xa35, reads port 0xa36, masks the low three bits, ORs a caller argument and writes the result to the data port, then reads a requested register. Verified that the I/O wrappers use IN/OUT (F.21 0x180010340/0x180010350; F.35 0x1800103a0/0x1800103b0). There are 18 direct call sites in each Setup; F.21 callers pass zero for the first argument and read, among others, 0x29–0x2e, 0x19/0x0e and 0x1a/0x0f. This is a separate firmware access path, not proof of the IT8617E register 0x4e semantics. None of the three SBPEI tables writes 0x4e. Runtime value previously observed was 0x2f; requiring low bits zero would be incorrect. The Linux module never modifies either bank candidate.

## Automatic-curve initialization bytes

Recomputed the SHA-256 of all three 624-byte SBPEI tables; they match the v0.3.3 evidence. The following raw ranges are assigned in the first block after 0x06 mask 0x9f value 0x00, in both versions. These are configuration bytes, not measured output duty.

| Candidate block | Profile 1 | Profile 2 | Profile 3 |
|---|---|---|---|
| 0x68–0x6e | 00 2a 5a 50 28 02 0f | 00 2c 4b 6e 95 03 0f | 00 2a 5a 91 10 02 0f |
| 0x70–0x76 | 00 2a 5a 46 10 02 0f | 00 2d 46 28 bc 02 0f | 00 2a 32 84 78 02 0f |

Other ITE chips provide a useful comparison, not a specification for IT8617E. The pinned [Linux next it87 source](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/+/85699c5d15457c83c2c7ec7c6a43259dec0819c1/drivers/hwmon/it87.c) uses base 0x68 for PWM2 automatic parameters; base+3 is starting PWM, and the same address is used as the separate manual duty register. The driver also distinguishes automatic and manual access and disallows ordinary duty writes in automatic mode. Its full-speed path uses a different sequence; this is not evidence that preloading is effective on IT8617E. IT8613E support has a similar register layout, see [upstream patch series](https://lists.openwall.net/linux-kernel/2026/08/29/570). No tested IT8617E control algorithm follows from this analogy. The former experiment treating 0x6b as live duty and clearing bit 7 of 0x16 is not electrically validated. In particular, a write may alter a curve parameter, be ignored, or use an unexpected polarity; the simulation cannot resolve that.

## SMM screening

Scanned 288 F.21 and 290 F.35 extracted PE files for instruction-byte patterns encoding immediate 0xa30/0xa35/0xa36 (MOV r16/r32 or PUSH imm32). Candidates in both: Setup, OEMDXE, three SBPEI copies, and Ip6Dxe (0xa30 only; not classified as an I/O access). Also disassembled 38 name-selected PE files per ROM (module names matching smm, smi, thermal, hwm or fan); objdump succeeded for all 76. F.21 had four literal matches, F.35 six. All were memory operands, not immediate port arguments:
- Both: AmdFchHWM 0x180001121, FchSmmInit 0x180022878, HpGenSwSmi 0x180000434, SmmCommunicate 0x180000559.
- F.35 additionally: OememSmiCore 0x180000bfc, HpUpdateLogSmm 0x180000b9c.

Reproduce with objdump -d -Mintel on the extracted PE files, searching for word-boundary 0xa30, 0xa35, 0xa36; see scripts/scan_firmware_ports.py. This screening does NOT exclude SMM: indirect I/O, protocol callbacks, computed ports, boot-script replay, TE files, unnamed or unextracted sections are outside the claim. Resource reservation and Linux mutex do not synchronize with SMM. Do not treat absence of direct literals as exclusive ownership.

## Driver changes

The diagnostic snapshot checks raw 0x4e for equality before/after, in addition to the existing 0x06 marker and base profile comparison. Two bounded reads of the 14 candidate curve bytes must match and their two overlapping bytes must agree with the base snapshot. If not, raw curve bytes are omitted and curve_snapshot_valid=no; mismatching but consistent values remain observable, not overwritten. curve_matches_bios is a comparison with the identified base profile only. No live PWM percentage or real fan identity is asserted.

hardware_control=unavailable and control_blockers are explicit; no physical write interface, no arbitrary register selection, no bank switch, no active firmware interaction. Existing simulated watchdog remains unchanged except version reporting. The bounded observation tool accepts v0.3.3 and v0.3.4, validates new fields and supports a manual noise label.

## Before actual hardware control

Electrical evidence is required for CFAN pin mapping, independent cooling, PWM polarity/frequency, Auto/Manual behavior, and ownership/recovery. The original CFAN remains in use; SFAN is not established as independent cooling. A hardware-independent protection mechanism must cover kernel hangs, not merely successful software rollback. Until then, physical control stays unavailable. No firmware flash, SMI trigger, disabling thermal safeguards or unsupervised write test is part of this version.

## Acceptance

Build CI, parser unit tests, then one bounded read-only observation on ALX-3, compare profile and curve fields. If the machine is noisy, label the observation noisy and compare against a quiet sample; if not, use quiet/unknown. Stop observing at 60 C Tctl or on invalid data. No synthetic load, no physical fan manipulation. Do not repeat the already accepted watchdog suite unless its code changes or a regression is suspected.
