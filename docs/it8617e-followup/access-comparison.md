# Accesses involving 0x4E and 0x4F in HP F.21 and F.35

The I/O pair identifies the address space. The HWM path uses index I/O port `0xA35` and data port `0xA36`. CMOS uses I/O ports `0x70/0x71`. VAs and file offsets refer to the extracted PE. The [instruction excerpts](annotated-disassembly.md) contain full hashes and bytes for the principal paths.

| Module / space | F.21 evidence | F.35 evidence | 0x4E | 0x4F and pairing | Finding |
|---|---|---|---|---|---|
| Setup / ITE HWM | helper `0x1800018C4`, file `0x18C4` | helper `0x1800018F0`, file `0x18F0` | Reads and writes `(old & 0xF8) \| selector` before each selected register read | No resolved HWM access, combined word or threshold comparison | RMW confirmed by original code. Purpose of the low field undetermined. |
| Setup / direct ITE HWM | `0x18000DF4C`, file `0xDF4C` | `0x18000DFB0`, file `0xDFB0` | No selection in either direct fan caller | Neither selected. Both callers combine the distinct pairs `19:0E`, `1A:0F`. | Direct CPU/System tach reads confirmed. |
| SBPEI outer copy 34 / ITE HWM | `0xFFED724B` | `0xFFED7313` | Absent from all three index columns and the fixed epilogue | `0x4D/0x4F` also absent. `0x4C=0x7F` in context `0x06[6:5]=10b`. | Table bytes confirmed. No combined threshold found. |
| SBPEI outer copy 35 / ITE HWM | `0xFFF7724B` | `0xFFF77313` | Same as outer copy 34 | Same three table hashes and selected indices. | Confirmed from both copies. |
| OEMDXE / ITE HWM | direct helper `0x1800002DC` | same | Absent from its resolved callers | Absent. The POST checks combine tachometer pairs and compare with fixed status values. | Confirmed by original code. The separate configuration path uses `0x2E/0x2F`. |
| OememDxeCore / CMOS | `0x180003FB4`, `0x180003FF8` | same | Read for equality with `0x77`. Separate handler writes 0. | If the first comparison passes, read `0x4F` for equality with `0x88`. Separate handler clears both bytes. | Two independent byte comparisons via `0x70/0x71`; defaults-request marker. |
| OememSmiCore / CMOS | `0x180005598 → 0x18000033C` | `0x1800058D4 → 0x18000033C` | Writes `0x77` | Then writes `0x88` to `0x4F` and enters `HpLoadDefaultRequest` path. | Paired CMOS writes confirmed. A separate F.35 reference to `[rbx+0xA36]` at `0x180000BFC` is a memory operand. |
| FchDxe / FchSmmInit / PCI config | FchDxe `0x180012526`, FchSmmInit `0x180013166` | same | Literal passed as a 32-bit indexed PCI RMW argument | No resolved ITE HWM pair. FchDxe loads index `0x4E`, forms base\|0x60 and calls `0x18000D0D0`. | Separate PCI space. |
| AmdFchHWM / MMIO, generic I/O | `0x1800014F0`, I/O dispatcher `0x180001940` | same | FCH uses MMIO base `0xFED80000`; generic I/O functions take port arguments | No resolved chain tying this pair to ITE HWM. | FCH path confirmed. The generic interface can accept computed ports. |
| CSMCORE, HPThermalDxe, HpThermalDiagnostic and other screened candidates | Both extracted executable sets | Both extracted executable sets | Confirmed HWM paths in this scan are the Setup, SBPEI and OEMDXE paths above | No other resolved HWM pair or Fan6 comparator found. | Static coverage has limits, especially computed ports, runtime protocol targets, AML name resolution and S3 replay. |

## Additional module identifiers

| Module | F.21 SHA-256 | F.35 SHA-256 |
|---|---|---|
| SBPEI, outer copy 35 | `b79801de98a6f08392a735b3bd7974d159804deafffa026f921961d97e337e2a` | `05c06df8ef292730916913f6de7bf525033550b7fa9a4f97c2e3d765e7dab523` |
| FchDxe | `8ce3bf3ad901a9892d23abfa129d08965d7d74db510a73bd13867b698ad00442` | `3d4f71c6c0041c351163faa606468ff83370c23cfe92cd041051f45771860b89` |
| FchSmmInit | `f705d8d16af40938f81bf83a4932d1d1542df1e029572f432414a25bd123df89` | `46782ad1730e22db91de77e524ba9a1639dbe13c5560ab7c4afd776f35b4a64c` |
| AmdFchHWM | `933d8d1c0a797da8901ec4bc1ec6b5a17f310696ab53d4e1887238abc0563ab5` | `01ba12eec4b7106e97bed454a53686122d581fcec6072c59ce8e0eec753e0065` |

The two SBPEI passes use x86 cdecl byte arguments. Their RMW instruction addresses differ by relocation and BIOS version, but the file offsets of the selected port and masks agree. In all four SBPEIs the 624-byte tables occupy `0x2240`, `0x24B0` and `0x2720`. Three profiles × two copies × two BIOS versions yield 12 checked table instances. The epilogue touches `0x00` and `0x06` directly before two operations through the Super I/O configuration window.

## Family comparison

**Confirmed for related controllers.** Linux `it87` uses `0x4D:0x4C` for the sixth tachometer and `0x4F:0x4E` for its minimum-speed limit in the shared register tables for supported six-fan parts such as IT8620E and IT8628E. The low and high limit bytes are read separately and combined. `IT8613E` is flagged for five fan channels, with individual availability checks. Coreboot uses `0x06[6:5]` for IT8613E EC banks 0–2. Its IT8613E lists contain `0x82/0x83` in bank 0 and `0x4C/0x4D` in bank 2; they omit `0x4E/0x4F` in these three lists. This documents the scope of that dump implementation. [Linux register arrays](https://github.com/torvalds/linux/blob/master/drivers/hwmon/it87.c#L247-L251) · [Linux IT8613E and six-fan models](https://github.com/torvalds/linux/blob/master/drivers/hwmon/it87.c#L521-L600) · [Coreboot IT8613E change](https://github.com/coreboot/coreboot/commit/dd5676e6e5a5e8e835cebcfb4e771451462be1da).

**Undetermined on IT8617E.** The 0x4E/0x4F Fan6 limit remains a family-based hypothesis. This follows from the model-specific source and the accessible HP paths above. An additional bank or a hardware-only comparator could exist outside the resolved code.
