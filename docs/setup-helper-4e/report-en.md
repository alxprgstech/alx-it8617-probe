# HP Iris-A8 (SSID 81B3) — IT8617E Setup helper at 0x4E

The exact routine is at **`0x1800018C4` in F.21** and **`0x1800018F0` in F.35**, with preferred image base `0x180000000`. Capstone disassembly of the original Setup PEs confirms the IDA listings. Both PEs match their corresponding RAW extraction and the expected SHA-256 values.

| Setup | SHA-256 | Select 0x4E | Read old byte | Write new byte | Select requested index / read |
|---|---|---|---|---|---|
| F.21 | `28738b8d217508465f67ee8232fcc8d17eacf954a970135a956dd6e0c21a1ce1` | `0x1800018E2` | `0x1800018EC` | `0x1800018FC` | `0x180001909 / 0x180001913` |
| F.35 | `1465ff228d7cf065e5354f6de7dcdc0b95adcde8922c9f707d87635b1d411098` | `0x18000190E` | `0x180001918` | `0x180001928` | `0x180001935 / 0x18000193F` |

The index port is **`0xA35`** and the data port is **`0xA36`**. The helper selects `0x4E`, reads the old byte and writes `(old & 0xF8) | CL` through the data port. Then it selects the register in `DL`, reads the data port, and stores the zero-extended byte at the pointer in `R8`. All 18 direct call sites per version pass `CL = 0`, so the write clears bits `[2:0]` and preserves bits `[7:3]`.

The inspected built-in path **leaves the written value in `0x4E`**. The HII callback (`0x180000D04 / 0x180000D30`) resolves question `0x0457` to the sensor dispatcher (`0x180001864 / 0x180001890`). The dispatcher and its handlers return without restoring the previous value. The callback also accepts a protocol-supplied list, so this result is scoped to the built-in handlers. The direct CPU/System Fan Speed reader (`0x18000DF4C / 0x18000DFB0`) uses the same ports without accessing `0x4E`.

| Read indices | Setup HII output |
|---|---|
| `29–2E` | System temperature1–6 |
| `19:0E`, `1A:0F`, `83:82` | Fan2 Speed, Fan3 Speed, Fan5 Speed |
| `20, 21, 22, 24, 25, 26` | VIN0, VIN1, VIN2, VIN4, VIN5, VIN6 |

**Fan5** reads `0x83` first as the high byte, then `0x82` as the low byte. Each byte read runs the helper's RMW. The two Fan5 calls are `0x180001BEA / 0x180001BF8` in F.21 and `0x180001C16 / 0x180001C24` in F.35. The handler updates HII string `0x0482`, paired with prompt `0x0481` (“Fan5 Speed”) in both IFR packages. The physical header and any hardware latching of the pair remain unverified.

Both Setup paths calculate integer RPM as `1,350,000 / (2 * count)`. The `0x4E` path uses zero for counts `0` and `0xFFFF`, then stores the low 16 bits of the quotient for other counts. The direct CPU/System path also treats `0x0FFF` as invalid and passes the full quotient to formatting. For `0x0FFF` the two displayed results are **164 RPM** and **N/A**, respectively.

The three tachometer pairs match the it87 register map used for IT8613E. The meaning of `0x4E[2:0]` on IT8617E is still open. In it87, `0x6B` and `0x73` are PWM2/PWM3 automatic start-duty parameters. This Setup helper never reads them. Instantaneous PWM duty on IT8617E remains unverified. [Linux it87](https://github.com/torvalds/linux/blob/master/drivers/hwmon/it87.c) · [Automatic PWM register handling](https://kernel.googlesource.com/pub/scm/linux/kernel/git/mricon/linux/+/refs/heads/b4/docs-pgp-guide/drivers/hwmon/it87.c).

[Complete helper listings and selected excerpts](annotated-disassembly.md) · [All 36 direct call sites](direct-calls.csv).
