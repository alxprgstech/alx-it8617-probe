# Reproduced BIOS evidence: HP 81B3 F.21 / F.35

Re-extracted original user-supplied SoftPaq executables in an offline environment without executing or flashing them. This document supersedes unverified addresses in the earlier bios-analysis.md where they differ. Static code evidence is not electrical validation.

## Artifact provenance (SHA-256 computed again)

| Artifact | F.21 | F.35 |
|---|---|---|
| Original download | [SP80766](https://ftp.hp.com/pub/softpaq/sp80501-81000/sp80766.exe) | [SP96823](https://ftp.hp.com/pub/softpaq/sp96501-97000/sp96823.exe) |
| SoftPaq size | 6041000 | 7105552 |
| SoftPaq SHA-256 | dae45b54081e5e96b51d687780fa1cefef1f7fd96d49466fff8ab70844c40abc | 2e7c2cb7407d807ec360a6a6c16aecdadc6c7cc571ada76ec62e1ba9ee56317b |
| Embedded CAB offset / size | 0x4ba60 / 5716394 | 0x4bd0c / 6780261 |
| Inner EXE | 081B3F21.exe (6985184 B) | 081B3F35.exe (8571584 B) |
| Inner EXE SHA-256 | a52a795bd6de3eb73eb89ec51c2f777c7cc58d7c895d2f238543ff288c4bd284 | 744bca854ede3852dd5419dc591d907697bab364b2e857695cd758e54100dddb |
| UCP @R00 offset | 0x3cf7d0 | 0x54fb30 |
| EFI compression header offset within @R00 | +16 | +16 |
| Decompressed ROM size | 8388608 | 8388608 |
| ROM SHA-256 | ae988150dcd0bc62e55a7153b35418b02244648a686d2e3b1be9796b156a26d5 | 0c1ab8e67cd5743dfd71d71191b6aa3695a45ba5b19059ddd67f82d6153f8c83 |

Extraction: embedded CAB via libarchive; EFI standard compression (PBIT=4) with bounded output, not Tiano PBIT=5; F21 declares a compressed length extending 3 bytes past its @R00 chunk, so the decoder was fed the available trailing bytes and stopped at exactly the declared 8 MiB output. ROM contains five outer FVs at 0x0, 0x140000, 0x180000, 0x6c0000, 0x760000 with valid FV header checksums. The DXE volume contains an inner LZMA-compressed FV (compression type 2), 0x87f000 / 0x88a000 bytes. Custom parser enumerated 305/306 non-padding FFS entries including duplicate PEI volumes. Counts depend on parser conventions. Full ROM and PE files are not redistributed. Extraction code used in this analysis was temporary; not yet part of the repository.

## Executable sections

| Module / FFS GUID | F.21 SHA-256 | F.35 SHA-256 |
|---|---|---|
| Setup / 899407d7-99fe-43d8-9a21-79ec328cac21 | 28738b8d217508465f67ee8232fcc8d17eacf954a970135a956dd6e0c21a1ce1 | 1465ff228d7cf065e5354f6de7dcdc0b95adcde8922c9f707d87635b1d411098 |
| OEMDXE / bfe205c9-5b17-4f8f-9375-89614af8e199 | fe41592df3884d8575ca8d5fe78101483b001ab70f73dc49c621f8442b43678e | c81dbd43ac1e06c9624e7b50bee9d41efbcb501a9b65fa5b725c169210262ff4 |
| SBPEI / c1fbd624-27ea-40d1-aa48-94c3dc5c7e0d (first outer copy) | 947e7c822476019c196dd4eeec5b3c45c7aa74a0d2500ad68bd0e476967b0f63 | 006e2c3bd8a37fe1ed2885a4ec2080a6d23a1c60edb5f39ded4b7049f228f2d4 |
| OememSmiCore / 0a602c5b-05a0-40c4-9181-edcd891d0002 | ba5a3bed9ec51be6b2b58b96516582c7594264ea02b658f95529b20add309d11 | cd81092e0d6a6398f6eab806ce804995cd08f3da9bec81beed3ebc99f60d9c89 |

SBPEI occurs twice with different relocation bases; the first copy was used here.

## Setup tachometer algorithm — reproduced

Disassemble the extracted PE32/PE32+ section using `objdump -d -Mintel Setup.pe`. The table lists VMAs, not file offsets:

| Finding | F.21 | F.35 |
|---|---|---|
| Direct HWM read helper, index 0xA35, data 0xA36 | 0x18000df4c | 0x18000dfb0 |
| First tach routine, high 0x19 then low 0x0e | 0x18000df78 | 0x18000dfdc |
| First division, load 0x149970 | 0x18000dff1 | 0x18000e055 |
| First HII output ID 0x057d | 0x18000e041 | 0x18000e0a5 |
| Second tach routine, high 0x1a then low 0x0f | 0x18000e064 | 0x18000e0c8 |
| Second division, load 0x149970 | 0x18000e0dd | 0x18000e141 |
| Second HII output ID 0x057f | 0x18000e12d | 0x18000e191 |

In both routines the bytes are combined as (high << 8) | low. Values 0, 0x0fff and 0xffff take a zero-result path. Otherwise the integer result is 1350000 / (2 * count), equivalent to floor(675000 / count). This confirms the BIOS calculation, not actual RPM or the electrical mapping to CFAN/SFAN. The earlier reference to F.35 0x18000e04f was the preceding LEA, not the constant load. The local 0x4e/0x2f constant in the routine is not a bank-selection operation in this direct helper.

## SBPEI — reproduced initialization profile comparison

At F.21 0xffed724b and F.35 0xffed7313 the function selects the index, reads the data, computes (old & mask) | value, then reselects the index and writes the result. Three branches iterate in increments of 3 until 0x270 bytes (208 triples). Each profile table is identical between F.21 and F.35.

| Profile | F.21 VMA | F.35 VMA | PE file offset in both | SHA-256 of 624 bytes in both |
|---|---|---|---|---|
| 1 | 0xffed9228 | 0xffed92f0 | 0x2240 | d6698b476148db23e324ba5a9a4d5846f89669c997a20aac1af8adc92ac2fdb5 |
| 2 | 0xffed9498 | 0xffed9560 | 0x24b0 | a18337bed85a6e359edd41a1775813158ec8129798f7f9ee3c6c6b0becdff274 |
| 3 | 0xffed9708 | 0xffed97d0 | 0x2720 | 4e04d86cc3c13746a6aadd3aa2d837fbf3eb48829c33189f1bf92c8005d5ccd7 |

The table includes operations on 0x06 with mask 0x9f and values 0x00/0x40; this is direct evidence that bits 5–6 are manipulated in initialization, consistent with the bank hypothesis. The entire register semantics are not established. The following nine bank-zero values (all full-byte assignments) are used for diagnostic comparison only:

| Register | Profile 1 | Profile 2 | Profile 3 |
|---|---|---|---|
| 0x0c | 00 | 00 | 00 |
| 0x13 | 60 | 60 | 60 |
| 0x14 | c0 | c0 | c0 |
| 0x15 | 00 | 00 | 00 |
| 0x16 | 90 | 90 | 90 |
| 0x17 | 90 | 84 | 80 |
| 0x63 | 80 | 80 | 80 |
| 0x6b | 50 | 6e | 91 |
| 0x73 | 46 | 28 | 84 |

Profile 1 agrees with historical ALX-3 readouts. Nine matching bytes identify a compatible snapshot, not exclusive ownership or proof that the entire firmware profile is active. Neither PWM polarity nor live duty, physical channel, valid minimum, atomicity or SMM exclusion is established. Do not copy entire tables into a running controller. OememSmiCore extracted; direct port search is insufficient to exclude indirect calls or concurrent access.

v0.3.3 only adds comparison and BIOS-equivalent tach calculations; no real data-port writes, no bank switch, no new control interface. See Issue #1 and #2 for remaining evidence.
