# Registers read through the Setup 0x4E helper

Each index has one direct call site per BIOS. A full pass through the built-in HII table uses VIN2 twice. All readings use selector 0. [Call sites and offsets](all-calls.csv).

| HWM index | Value in Pc Health Status | HII prompt → result | F.21 call VA | F.35 call VA | Use |
|---|---|---|---|---|---|
| `0x0E` | Fan2 Speed | `0x047D` → `0x047E` | `0x180001B10` | `0x180001B3C` | low byte, second read |
| `0x0F` | Fan3 Speed | `0x047F` → `0x0480` | `0x180001B84` | `0x180001BB0` | low byte, second read |
| `0x19` | Fan2 Speed | `0x047D` → `0x047E` | `0x180001B02` | `0x180001B2E` | high byte, first read |
| `0x1A` | Fan3 Speed | `0x047F` → `0x0480` | `0x180001B76` | `0x180001BA2` | high byte, first read |
| `0x20` | VIN0 | `0x0483` → `0x0484` | `0x180001C5E` | `0x180001C8A` | single byte |
| `0x21` | VIN1 | `0x0485` → `0x0486` | `0x180001C9E` | `0x180001CCA` | single byte |
| `0x22` | VIN2 | `0x0487` → `0x0488` | `0x180001CDE` | `0x180001D0A` | single byte |
| `0x24` | VIN4 | `0x0489` → `0x048A` | `0x180001D1E` | `0x180001D4A` | single byte |
| `0x25` | VIN5 | `0x048B` → `0x048C` | `0x180001D5E` | `0x180001D8A` | single byte |
| `0x26` | VIN6 | `0x048D` → `0x048E` | `0x180001D9E` | `0x180001DCA` | single byte |
| `0x29` | System temperature1 | `0x0471` → `0x0472` | `0x180001952` | `0x18000197E` | single byte |
| `0x2A` | System temperature2 | `0x0473` → `0x0474` | `0x18000199A` | `0x1800019C6` | single byte |
| `0x2B` | System temperature3 | `0x0475` → `0x0476` | `0x1800019E2` | `0x180001A0E` | single byte |
| `0x2C` | System temperature4 | `0x0477` → `0x0478` | `0x180001A2A` | `0x180001A56` | single byte |
| `0x2D` | System temperature5 | `0x0479` → `0x047A` | `0x180001A72` | `0x180001A9E` | single byte |
| `0x2E` | System temperature6 | `0x047B` → `0x047C` | `0x180001ABA` | `0x180001AE6` | single byte |
| `0x82` | Fan5 Speed | `0x0481` → `0x0482` | `0x180001BF8` | `0x180001C24` | low byte, second read |
| `0x83` | Fan5 Speed | `0x0481` → `0x0482` | `0x180001BEA` | `0x180001C16` | high byte, first read |
