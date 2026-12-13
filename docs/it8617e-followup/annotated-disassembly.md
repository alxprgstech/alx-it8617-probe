# Instruction bytes from the original executable sections

Capstone x86 decodes verified against IDA function boundaries. Addresses are preferred virtual addresses. Offsets are relative to the extracted PE. Ranges omit unrelated instructions and use original bytes. The shown operations describe firmware behavior.

## F.21

### Setup 0x4E helper

SHA-256 `28738b8d217508465f67ee8232fcc8d17eacf954a970135a956dd6e0c21a1ce1`. Function entry `0x1800018C4`, file offset `0x18C4`.

```text
VA           offset  bytes                      instruction
; Preserve DL and CL, then RMW 0x4E and read the requested index.
001800018D3  0018D3  40 8a fa                   mov      dil, dl
001800018D6  0018D6  8a d9                      mov      bl, cl
001800018D8  0018D8  b9 35 0a 00 00             mov      ecx, 0xa35
001800018DD  0018DD  b2 4e                      mov      dl, 0x4e
001800018DF  0018DF  49 8b f0                   mov      rsi, r8
001800018E2  0018E2  e8 69 ea 00 00             call     0x180010350
001800018E7  0018E7  b9 36 0a 00 00             mov      ecx, 0xa36
001800018EC  0018EC  e8 4f ea 00 00             call     0x180010340
001800018F1  0018F1  b9 36 0a 00 00             mov      ecx, 0xa36
001800018F6  0018F6  24 f8                      and      al, 0xf8
001800018F8  0018F8  0a c3                      or       al, bl
001800018FA  0018FA  8a d0                      mov      dl, al
001800018FC  0018FC  e8 4f ea 00 00             call     0x180010350
00180001901  001901  b9 35 0a 00 00             mov      ecx, 0xa35
00180001906  001906  40 8a d7                   mov      dl, dil
00180001909  001909  e8 42 ea 00 00             call     0x180010350
0018000190E  00190E  b9 36 0a 00 00             mov      ecx, 0xa36
00180001913  001913  e8 28 ea 00 00             call     0x180010340
...
; Store zero-extended byte through the caller pointer.
0018000191D  00191D  44 0f b6 d8                movzx    r11d, al
00180001921  001921  4c 89 1e                   mov      qword ptr [rsi], r11
...
; Input wrapper uses CX as I/O port.
00180010340  010340  66 8b d1                   mov      dx, cx
00180010343  010343  ec                         in       al, dx
00180010344  010344  c3                         ret      
...
; Output wrapper takes port in CX and byte in DL.
00180010350  010350  8a c2                      mov      al, dl
00180010352  010352  66 8b d1                   mov      dx, cx
00180010355  010355  ee                         out      dx, al
00180010356  010356  c3                         ret      
```

### Setup Fan5 Speed

SHA-256 `28738b8d217508465f67ee8232fcc8d17eacf954a970135a956dd6e0c21a1ce1`. Function entry `0x180001BC8`, file offset `0x1BC8`.

```text
VA           offset  bytes                      instruction
; HII result 0x0482, high byte first, full count, two reserved values, integer division and low 16-bit RPM.
00180001BCE  001BCE  b8 82 04 00 00             mov      eax, 0x482
00180001BD3  001BD3  48 8b d9                   mov      rbx, rcx
00180001BD6  001BD6  c6 41 02 03                mov      byte ptr [rcx + 2], 3
00180001BDA  001BDA  c6 41 0b 00                mov      byte ptr [rcx + 0xb], 0
00180001BDE  001BDE  66 89 01                   mov      word ptr [rcx], ax
00180001BE1  001BE1  4c 8d 44 24 30             lea      r8, [rsp + 0x30]
00180001BE6  001BE6  33 c9                      xor      ecx, ecx
00180001BE8  001BE8  b2 83                      mov      dl, 0x83
00180001BEA  001BEA  e8 d5 fc ff ff             call     0x1800018c4
00180001BEF  001BEF  4c 8d 44 24 38             lea      r8, [rsp + 0x38]
00180001BF4  001BF4  b2 82                      mov      dl, 0x82
00180001BF6  001BF6  33 c9                      xor      ecx, ecx
00180001BF8  001BF8  e8 c7 fc ff ff             call     0x1800018c4
00180001BFD  001BFD  48 8b 4c 24 30             mov      rcx, qword ptr [rsp + 0x30]
00180001C02  001C02  48 c1 e1 08                shl      rcx, 8
00180001C06  001C06  48 0b 4c 24 38             or       rcx, qword ptr [rsp + 0x38]
00180001C0B  001C0B  48 81 f9 ff ff 00 00       cmp      rcx, 0xffff
00180001C12  001C12  74 1b                      je       0x180001c2f
00180001C14  001C14  48 85 c9                   test     rcx, rcx
00180001C17  001C17  74 16                      je       0x180001c2f
00180001C19  001C19  48 03 c9                   add      rcx, rcx
00180001C1C  001C1C  33 d2                      xor      edx, edx
00180001C1E  001C1E  b8 70 99 14 00             mov      eax, 0x149970
00180001C23  001C23  48 f7 f1                   div      rcx
00180001C26  001C26  0f b7 c8                   movzx    ecx, ax
00180001C29  001C29  48 89 4b 03                mov      qword ptr [rbx + 3], rcx
00180001C2D  001C2D  eb 05                      jmp      0x180001c34
00180001C2F  001C2F  48 83 63 03 00             and      qword ptr [rbx + 3], 0
```

### Setup direct CPU Fan Speed

SHA-256 `28738b8d217508465f67ee8232fcc8d17eacf954a970135a956dd6e0c21a1ce1`. Function entry `0x18000DF78`, file offset `0xDF78`.

```text
VA           offset  bytes                      instruction
; Direct helper at 0x18000DF4C selects only the requested index.
0018000DF52  00DF52  b9 35 0a 00 00             mov      ecx, 0xa35
0018000DF57  00DF57  49 8b d8                   mov      rbx, r8
0018000DF5A  00DF5A  e8 f1 23 00 00             call     0x180010350
0018000DF5F  00DF5F  b9 36 0a 00 00             mov      ecx, 0xa36
0018000DF64  00DF64  e8 d7 23 00 00             call     0x180010340
...
; Two direct byte reads, full-width combine and count rejection before division.
0018000DF91  00DF91  4d 8d 43 c8                lea      r8, [r11 - 0x38]
0018000DF95  00DF95  49 89 43 d0                mov      qword ptr [r11 - 0x30], rax
0018000DF99  00DF99  33 c0                      xor      eax, eax
0018000DF9B  00DF9B  b2 19                      mov      dl, 0x19
0018000DF9D  00DF9D  33 c9                      xor      ecx, ecx
0018000DF9F  00DF9F  49 89 43 d8                mov      qword ptr [r11 - 0x28], rax
0018000DFA3  00DFA3  49 89 43 e0                mov      qword ptr [r11 - 0x20], rax
0018000DFA7  00DFA7  49 89 43 e8                mov      qword ptr [r11 - 0x18], rax
0018000DFAB  00DFAB  e8 9c ff ff ff             call     0x18000df4c
0018000DFB0  00DFB0  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000DFB6  00DFB6  41 c1 e3 08                shl      r11d, 8
0018000DFBA  00DFBA  4c 8d 44 24 20             lea      r8, [rsp + 0x20]
0018000DFBF  00DFBF  b2 0e                      mov      dl, 0xe
0018000DFC1  00DFC1  33 c9                      xor      ecx, ecx
0018000DFC3  00DFC3  49 63 db                   movsxd   rbx, r11d
0018000DFC6  00DFC6  e8 81 ff ff ff             call     0x18000df4c
0018000DFCB  00DFCB  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000DFD1  00DFD1  49 0b db                   or       rbx, r11
0018000DFD4  00DFD4  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
0018000DFDB  00DFDB  74 1e                      je       0x18000dffb
0018000DFDD  00DFDD  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
0018000DFE4  00DFE4  74 15                      je       0x18000dffb
0018000DFE6  00DFE6  48 85 db                   test     rbx, rbx
0018000DFE9  00DFE9  74 10                      je       0x18000dffb
0018000DFEB  00DFEB  48 8d 0c 1b                lea      rcx, [rbx + rbx]
0018000DFEF  00DFEF  33 d2                      xor      edx, edx
0018000DFF1  00DFF1  b8 70 99 14 00             mov      eax, 0x149970
0018000DFF6  00DFF6  48 f7 f1                   div      rcx
0018000DFF9  00DFF9  eb 02                      jmp      0x18000dffd
0018000DFFB  00DFFB  33 c0                      xor      eax, eax
```

### Setup direct System Fan Speed

SHA-256 `28738b8d217508465f67ee8232fcc8d17eacf954a970135a956dd6e0c21a1ce1`. Function entry `0x18000E064`, file offset `0xE064`.

```text
VA           offset  bytes                      instruction
; Read the distinct System Fan pair, combine and reject the same three invalid values.
0018000E085  00E085  33 c0                      xor      eax, eax
0018000E087  00E087  b2 1a                      mov      dl, 0x1a
0018000E089  00E089  33 c9                      xor      ecx, ecx
0018000E08B  00E08B  49 89 43 d8                mov      qword ptr [r11 - 0x28], rax
0018000E08F  00E08F  49 89 43 e0                mov      qword ptr [r11 - 0x20], rax
0018000E093  00E093  49 89 43 e8                mov      qword ptr [r11 - 0x18], rax
0018000E097  00E097  e8 b0 fe ff ff             call     0x18000df4c
0018000E09C  00E09C  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000E0A2  00E0A2  41 c1 e3 08                shl      r11d, 8
0018000E0A6  00E0A6  4c 8d 44 24 20             lea      r8, [rsp + 0x20]
0018000E0AB  00E0AB  b2 0f                      mov      dl, 0xf
0018000E0AD  00E0AD  33 c9                      xor      ecx, ecx
0018000E0AF  00E0AF  49 63 db                   movsxd   rbx, r11d
0018000E0B2  00E0B2  e8 95 fe ff ff             call     0x18000df4c
0018000E0B7  00E0B7  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000E0BD  00E0BD  49 0b db                   or       rbx, r11
0018000E0C0  00E0C0  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
0018000E0C7  00E0C7  74 1e                      je       0x18000e0e7
0018000E0C9  00E0C9  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
0018000E0D0  00E0D0  74 15                      je       0x18000e0e7
0018000E0D2  00E0D2  48 85 db                   test     rbx, rbx
0018000E0D5  00E0D5  74 10                      je       0x18000e0e7
0018000E0D7  00E0D7  48 8d 0c 1b                lea      rcx, [rbx + rbx]
0018000E0DB  00E0DB  33 d2                      xor      edx, edx
0018000E0DD  00E0DD  b8 70 99 14 00             mov      eax, 0x149970
0018000E0E2  00E0E2  48 f7 f1                   div      rcx
0018000E0E5  00E0E5  eb 02                      jmp      0x18000e0e9
0018000E0E7  00E0E7  33 c0                      xor      eax, eax
```

### OEMDXE POST diagnostics

SHA-256 `fe41592df3884d8575ca8d5fe78101483b001ab70f73dc49c621f8442b43678e`. Function entry `0x180000308`, file offset `0x308`.

```text
VA           offset  bytes                      instruction
; CPU check rejects 0xFFFF and 0x0FFF, reports code 0xFFFF0009.
0018000033D  00033D  49 0b db                   or       rbx, r11
00180000340  000340  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
00180000347  000347  74 09                      je       0x180000352
00180000349  000349  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
00180000350  000350  75 1b                      jne      0x18000036d
00180000352  000352  48 83 64 24 20 00          and      qword ptr [rsp + 0x20], 0
00180000358  000358  45 33 c9                   xor      r9d, r9d
0018000035B  00035B  45 33 c0                   xor      r8d, r8d
0018000035E  00035E  ba 09 00 ff ff             mov      edx, 0xffff0009
00180000363  000363  b9 02 00 00 40             mov      ecx, 0x40000002
...
; System check at 0x180000374 reports code 0xFFFF000B for the same values.
001800003A9  0003A9  49 0b db                   or       rbx, r11
001800003AC  0003AC  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
001800003B3  0003B3  74 09                      je       0x1800003be
001800003B5  0003B5  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
001800003BC  0003BC  75 1b                      jne      0x1800003d9
001800003BE  0003BE  48 83 64 24 20 00          and      qword ptr [rsp + 0x20], 0
001800003C4  0003C4  45 33 c9                   xor      r9d, r9d
001800003C7  0003C7  45 33 c0                   xor      r8d, r8d
001800003CA  0003CA  ba 0b 00 ff ff             mov      edx, 0xffff000b
001800003CF  0003CF  b9 02 00 00 40             mov      ecx, 0x40000002
```

### OememDxeCore CMOS pair

SHA-256 `6bee084557e87af1cfe3d72202e92798ed226bf7e749ba414c55705633e00f75`. Function entry `0x180003FB4`, file offset `0x3FB4`.

```text
VA           offset  bytes                      instruction
; Compare CMOS index 0x4E with 0x77, then 0x4F with 0x88.
00180003FB8  003FB8  b9 70 00 00 00             mov      ecx, 0x70
00180003FBD  003FBD  b2 4e                      mov      dl, 0x4e
00180003FBF  003FBF  e8 7c 89 00 00             call     0x18000c940
00180003FC4  003FC4  b9 71 00 00 00             mov      ecx, 0x71
00180003FC9  003FC9  e8 32 89 00 00             call     0x18000c900
00180003FCE  003FCE  3c 77                      cmp      al, 0x77
00180003FD0  003FD0  75 1e                      jne      0x180003ff0
00180003FD2  003FD2  b9 70 00 00 00             mov      ecx, 0x70
00180003FD7  003FD7  b2 4f                      mov      dl, 0x4f
00180003FD9  003FD9  e8 62 89 00 00             call     0x18000c940
00180003FDE  003FDE  b9 71 00 00 00             mov      ecx, 0x71
00180003FE3  003FE3  e8 18 89 00 00             call     0x18000c900
00180003FE8  003FE8  3c 88                      cmp      al, 0x88
00180003FEA  003FEA  75 04                      jne      0x180003ff0
...
; Independent function at 0x180003FF8 clears each byte via I/O 0x70/0x71.
00180003FFC  003FFC  b9 70 00 00 00             mov      ecx, 0x70
00180004001  004001  b2 4e                      mov      dl, 0x4e
00180004003  004003  e8 38 89 00 00             call     0x18000c940
00180004008  004008  b9 71 00 00 00             mov      ecx, 0x71
0018000400D  00400D  33 d2                      xor      edx, edx
0018000400F  00400F  e8 2c 89 00 00             call     0x18000c940
00180004014  004014  b9 70 00 00 00             mov      ecx, 0x70
00180004019  004019  b2 4f                      mov      dl, 0x4f
0018000401B  00401B  e8 20 89 00 00             call     0x18000c940
00180004020  004020  b9 71 00 00 00             mov      ecx, 0x71
00180004025  004025  33 d2                      xor      edx, edx
00180004027  004027  48 83 c4 28                add      rsp, 0x28
0018000402B  00402B  e9 10 89 00 00             jmp      0x18000c940
```

### OememSmiCore CMOS pair

SHA-256 `ba5a3bed9ec51be6b2b58b96516582c7594264ea02b658f95529b20add309d11`. Function entry `0x180005598`, file offset `0x5598`.

```text
VA           offset  bytes                      instruction
; Set the two CMOS markers before the HpLoadDefaultRequest path.
001800055A1  0055A1  b2 77                      mov      dl, 0x77
001800055A3  0055A3  b1 4e                      mov      cl, 0x4e
001800055A5  0055A5  c6 44 24 40 02             mov      byte ptr [rsp + 0x40], 2
001800055AA  0055AA  c6 05 e7 49 00 00 01       mov      byte ptr [rip + 0x49e7], 1
001800055B1  0055B1  e8 86 ad ff ff             call     0x18000033c
001800055B6  0055B6  b2 88                      mov      dl, 0x88
001800055B8  0055B8  b1 4f                      mov      cl, 0x4f
001800055BA  0055BA  e8 7d ad ff ff             call     0x18000033c
...
; Helper at 0x18000033C sends the provided index and byte through CMOS I/O.
00180000344  000344  8a d1                      mov      dl, cl
00180000346  000346  b9 70 00 00 00             mov      ecx, 0x70
0018000034B  00034B  e8 d0 62 00 00             call     0x180006620
00180000350  000350  b9 71 00 00 00             mov      ecx, 0x71
00180000355  000355  8a d3                      mov      dl, bl
00180000357  000357  48 83 c4 20                add      rsp, 0x20
0018000035B  00035B  5b                         pop      rbx
0018000035C  00035C  e9 bf 62 00 00             jmp      0x180006620
```

### SBPEI outer copy 34

SHA-256 `947e7c822476019c196dd4eeec5b3c45c7aa74a0d2500ad68bd0e476967b0f63`. Function entry `0xFFED724B`, file offset `0x263`.

```text
VA           offset  bytes                      instruction
; Indexed RMW with computed data port = index port + 1 and mask/value from the table.
000FFED7253  00026B  bf 35 0a 00 00             mov      edi, 0xa35
000FFED7258  000270  57                         push     edi
000FFED7259  000271  e8 51 0c 00 00             call     0xffed7eaf
000FFED725E  000276  8d 77 01                   lea      esi, [edi + 1]
000FFED7261  000279  56                         push     esi
000FFED7262  00027A  e8 41 0c 00 00             call     0xffed7ea8
000FFED7267  00027F  22 45 0c                   and      al, byte ptr [ebp + 0xc]
000FFED726A  000282  ff 75 08                   push     dword ptr [ebp + 8]
000FFED726D  000285  0a 45 10                   or       al, byte ptr [ebp + 0x10]
000FFED7270  000288  57                         push     edi
000FFED7271  000289  88 45 0c                   mov      byte ptr [ebp + 0xc], al
000FFED7274  00028C  e8 36 0c 00 00             call     0xffed7eaf
000FFED7279  000291  ff 75 0c                   push     dword ptr [ebp + 0xc]
000FFED727C  000294  56                         push     esi
000FFED727D  000295  e8 2d 0c 00 00             call     0xffed7eaf
...
; Fixed epilogue after the table writes only indices 0x00 and 0x06 in HWM space.
000FFED737F  000397  6a 00                      push     0
000FFED7381  000399  bf 35 0a 00 00             mov      edi, 0xa35
000FFED7386  00039E  57                         push     edi
000FFED7387  00039F  e8 23 0b 00 00             call     0xffed7eaf
000FFED738C  0003A4  6a 13                      push     0x13
000FFED738E  0003A6  8d 77 01                   lea      esi, [edi + 1]
000FFED7391  0003A9  56                         push     esi
000FFED7392  0003AA  e8 18 0b 00 00             call     0xffed7eaf
000FFED7397  0003AF  6a 06                      push     6
000FFED7399  0003B1  57                         push     edi
000FFED739A  0003B2  e8 10 0b 00 00             call     0xffed7eaf
000FFED739F  0003B7  6a 00                      push     0
000FFED73A1  0003B9  56                         push     esi
000FFED73A2  0003BA  e8 08 0b 00 00             call     0xffed7eaf
```

SBPEI profile entries 1, 102, 154, 191, 194 and 198 (zero-based). Offsets are relative to the extracted module. Bytes are index, mask, value.

```text
2240  2243: 06 9f 00    2372: 06 9f 40    240E: 4c 00 7f    247D: 06 00 00    2486: 06 00 40    2492: 06 00 00
24B0  24B3: 06 9f 00    25E2: 06 9f 40    267E: 4c 00 7f    26ED: 06 00 00    26F6: 06 00 40    2702: 06 00 00
2720  2723: 06 9f 00    2852: 06 9f 40    28EE: 4c 00 7f    295D: 06 00 00    2966: 06 00 40    2972: 06 00 00
```

## F.35

### Setup 0x4E helper

SHA-256 `1465ff228d7cf065e5354f6de7dcdc0b95adcde8922c9f707d87635b1d411098`. Function entry `0x1800018F0`, file offset `0x18F0`.

```text
VA           offset  bytes                      instruction
; Preserve DL and CL, then RMW 0x4E and read the requested index.
001800018FF  0018FF  40 8a fa                   mov      dil, dl
00180001902  001902  8a d9                      mov      bl, cl
00180001904  001904  b9 35 0a 00 00             mov      ecx, 0xa35
00180001909  001909  b2 4e                      mov      dl, 0x4e
0018000190B  00190B  49 8b f0                   mov      rsi, r8
0018000190E  00190E  e8 9d ea 00 00             call     0x1800103b0
00180001913  001913  b9 36 0a 00 00             mov      ecx, 0xa36
00180001918  001918  e8 83 ea 00 00             call     0x1800103a0
0018000191D  00191D  b9 36 0a 00 00             mov      ecx, 0xa36
00180001922  001922  24 f8                      and      al, 0xf8
00180001924  001924  0a c3                      or       al, bl
00180001926  001926  8a d0                      mov      dl, al
00180001928  001928  e8 83 ea 00 00             call     0x1800103b0
0018000192D  00192D  b9 35 0a 00 00             mov      ecx, 0xa35
00180001932  001932  40 8a d7                   mov      dl, dil
00180001935  001935  e8 76 ea 00 00             call     0x1800103b0
0018000193A  00193A  b9 36 0a 00 00             mov      ecx, 0xa36
0018000193F  00193F  e8 5c ea 00 00             call     0x1800103a0
...
; Store zero-extended byte through the caller pointer.
00180001949  001949  44 0f b6 d8                movzx    r11d, al
0018000194D  00194D  4c 89 1e                   mov      qword ptr [rsi], r11
...
; Input wrapper uses CX as I/O port.
001800103A0  0103A0  66 8b d1                   mov      dx, cx
001800103A3  0103A3  ec                         in       al, dx
001800103A4  0103A4  c3                         ret      
...
; Output wrapper takes port in CX and byte in DL.
001800103B0  0103B0  8a c2                      mov      al, dl
001800103B2  0103B2  66 8b d1                   mov      dx, cx
001800103B5  0103B5  ee                         out      dx, al
001800103B6  0103B6  c3                         ret      
```

### Setup Fan5 Speed

SHA-256 `1465ff228d7cf065e5354f6de7dcdc0b95adcde8922c9f707d87635b1d411098`. Function entry `0x180001BF4`, file offset `0x1BF4`.

```text
VA           offset  bytes                      instruction
; HII result 0x0482, high byte first, full count, two reserved values, integer division and low 16-bit RPM.
00180001BFA  001BFA  b8 82 04 00 00             mov      eax, 0x482
00180001BFF  001BFF  48 8b d9                   mov      rbx, rcx
00180001C02  001C02  c6 41 02 03                mov      byte ptr [rcx + 2], 3
00180001C06  001C06  c6 41 0b 00                mov      byte ptr [rcx + 0xb], 0
00180001C0A  001C0A  66 89 01                   mov      word ptr [rcx], ax
00180001C0D  001C0D  4c 8d 44 24 30             lea      r8, [rsp + 0x30]
00180001C12  001C12  33 c9                      xor      ecx, ecx
00180001C14  001C14  b2 83                      mov      dl, 0x83
00180001C16  001C16  e8 d5 fc ff ff             call     0x1800018f0
00180001C1B  001C1B  4c 8d 44 24 38             lea      r8, [rsp + 0x38]
00180001C20  001C20  b2 82                      mov      dl, 0x82
00180001C22  001C22  33 c9                      xor      ecx, ecx
00180001C24  001C24  e8 c7 fc ff ff             call     0x1800018f0
00180001C29  001C29  48 8b 4c 24 30             mov      rcx, qword ptr [rsp + 0x30]
00180001C2E  001C2E  48 c1 e1 08                shl      rcx, 8
00180001C32  001C32  48 0b 4c 24 38             or       rcx, qword ptr [rsp + 0x38]
00180001C37  001C37  48 81 f9 ff ff 00 00       cmp      rcx, 0xffff
00180001C3E  001C3E  74 1b                      je       0x180001c5b
00180001C40  001C40  48 85 c9                   test     rcx, rcx
00180001C43  001C43  74 16                      je       0x180001c5b
00180001C45  001C45  48 03 c9                   add      rcx, rcx
00180001C48  001C48  33 d2                      xor      edx, edx
00180001C4A  001C4A  b8 70 99 14 00             mov      eax, 0x149970
00180001C4F  001C4F  48 f7 f1                   div      rcx
00180001C52  001C52  0f b7 c8                   movzx    ecx, ax
00180001C55  001C55  48 89 4b 03                mov      qword ptr [rbx + 3], rcx
00180001C59  001C59  eb 05                      jmp      0x180001c60
00180001C5B  001C5B  48 83 63 03 00             and      qword ptr [rbx + 3], 0
```

### Setup direct CPU Fan Speed

SHA-256 `1465ff228d7cf065e5354f6de7dcdc0b95adcde8922c9f707d87635b1d411098`. Function entry `0x18000DFDC`, file offset `0xDFDC`.

```text
VA           offset  bytes                      instruction
; Direct helper at 0x18000DFB0 selects only the requested index.
0018000DFB6  00DFB6  b9 35 0a 00 00             mov      ecx, 0xa35
0018000DFBB  00DFBB  49 8b d8                   mov      rbx, r8
0018000DFBE  00DFBE  e8 ed 23 00 00             call     0x1800103b0
0018000DFC3  00DFC3  b9 36 0a 00 00             mov      ecx, 0xa36
0018000DFC8  00DFC8  e8 d3 23 00 00             call     0x1800103a0
...
; Two direct byte reads, full-width combine and count rejection before division.
0018000DFF5  00DFF5  4d 8d 43 c8                lea      r8, [r11 - 0x38]
0018000DFF9  00DFF9  49 89 43 d0                mov      qword ptr [r11 - 0x30], rax
0018000DFFD  00DFFD  33 c0                      xor      eax, eax
0018000DFFF  00DFFF  b2 19                      mov      dl, 0x19
0018000E001  00E001  33 c9                      xor      ecx, ecx
0018000E003  00E003  49 89 43 d8                mov      qword ptr [r11 - 0x28], rax
0018000E007  00E007  49 89 43 e0                mov      qword ptr [r11 - 0x20], rax
0018000E00B  00E00B  49 89 43 e8                mov      qword ptr [r11 - 0x18], rax
0018000E00F  00E00F  e8 9c ff ff ff             call     0x18000dfb0
0018000E014  00E014  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000E01A  00E01A  41 c1 e3 08                shl      r11d, 8
0018000E01E  00E01E  4c 8d 44 24 20             lea      r8, [rsp + 0x20]
0018000E023  00E023  b2 0e                      mov      dl, 0xe
0018000E025  00E025  33 c9                      xor      ecx, ecx
0018000E027  00E027  49 63 db                   movsxd   rbx, r11d
0018000E02A  00E02A  e8 81 ff ff ff             call     0x18000dfb0
0018000E02F  00E02F  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000E035  00E035  49 0b db                   or       rbx, r11
0018000E038  00E038  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
0018000E03F  00E03F  74 1e                      je       0x18000e05f
0018000E041  00E041  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
0018000E048  00E048  74 15                      je       0x18000e05f
0018000E04A  00E04A  48 85 db                   test     rbx, rbx
0018000E04D  00E04D  74 10                      je       0x18000e05f
0018000E04F  00E04F  48 8d 0c 1b                lea      rcx, [rbx + rbx]
0018000E053  00E053  33 d2                      xor      edx, edx
0018000E055  00E055  b8 70 99 14 00             mov      eax, 0x149970
0018000E05A  00E05A  48 f7 f1                   div      rcx
0018000E05D  00E05D  eb 02                      jmp      0x18000e061
0018000E05F  00E05F  33 c0                      xor      eax, eax
```

### Setup direct System Fan Speed

SHA-256 `1465ff228d7cf065e5354f6de7dcdc0b95adcde8922c9f707d87635b1d411098`. Function entry `0x18000E0C8`, file offset `0xE0C8`.

```text
VA           offset  bytes                      instruction
; Read the distinct System Fan pair, combine and reject the same three invalid values.
0018000E0E9  00E0E9  33 c0                      xor      eax, eax
0018000E0EB  00E0EB  b2 1a                      mov      dl, 0x1a
0018000E0ED  00E0ED  33 c9                      xor      ecx, ecx
0018000E0EF  00E0EF  49 89 43 d8                mov      qword ptr [r11 - 0x28], rax
0018000E0F3  00E0F3  49 89 43 e0                mov      qword ptr [r11 - 0x20], rax
0018000E0F7  00E0F7  49 89 43 e8                mov      qword ptr [r11 - 0x18], rax
0018000E0FB  00E0FB  e8 b0 fe ff ff             call     0x18000dfb0
0018000E100  00E100  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000E106  00E106  41 c1 e3 08                shl      r11d, 8
0018000E10A  00E10A  4c 8d 44 24 20             lea      r8, [rsp + 0x20]
0018000E10F  00E10F  b2 0f                      mov      dl, 0xf
0018000E111  00E111  33 c9                      xor      ecx, ecx
0018000E113  00E113  49 63 db                   movsxd   rbx, r11d
0018000E116  00E116  e8 95 fe ff ff             call     0x18000dfb0
0018000E11B  00E11B  44 0f b6 5c 24 20          movzx    r11d, byte ptr [rsp + 0x20]
0018000E121  00E121  49 0b db                   or       rbx, r11
0018000E124  00E124  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
0018000E12B  00E12B  74 1e                      je       0x18000e14b
0018000E12D  00E12D  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
0018000E134  00E134  74 15                      je       0x18000e14b
0018000E136  00E136  48 85 db                   test     rbx, rbx
0018000E139  00E139  74 10                      je       0x18000e14b
0018000E13B  00E13B  48 8d 0c 1b                lea      rcx, [rbx + rbx]
0018000E13F  00E13F  33 d2                      xor      edx, edx
0018000E141  00E141  b8 70 99 14 00             mov      eax, 0x149970
0018000E146  00E146  48 f7 f1                   div      rcx
0018000E149  00E149  eb 02                      jmp      0x18000e14d
0018000E14B  00E14B  33 c0                      xor      eax, eax
```

### OEMDXE POST diagnostics

SHA-256 `c81dbd43ac1e06c9624e7b50bee9d41efbcb501a9b65fa5b725c169210262ff4`. Function entry `0x180000308`, file offset `0x308`.

```text
VA           offset  bytes                      instruction
; CPU check rejects 0xFFFF and 0x0FFF, reports code 0xFFFF0009.
0018000033D  00033D  49 0b db                   or       rbx, r11
00180000340  000340  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
00180000347  000347  74 09                      je       0x180000352
00180000349  000349  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
00180000350  000350  75 1b                      jne      0x18000036d
00180000352  000352  48 83 64 24 20 00          and      qword ptr [rsp + 0x20], 0
00180000358  000358  45 33 c9                   xor      r9d, r9d
0018000035B  00035B  45 33 c0                   xor      r8d, r8d
0018000035E  00035E  ba 09 00 ff ff             mov      edx, 0xffff0009
00180000363  000363  b9 02 00 00 40             mov      ecx, 0x40000002
...
; System check at 0x180000374 reports code 0xFFFF000B for the same values.
001800003A9  0003A9  49 0b db                   or       rbx, r11
001800003AC  0003AC  48 81 fb ff ff 00 00       cmp      rbx, 0xffff
001800003B3  0003B3  74 09                      je       0x1800003be
001800003B5  0003B5  48 81 fb ff 0f 00 00       cmp      rbx, 0xfff
001800003BC  0003BC  75 1b                      jne      0x1800003d9
001800003BE  0003BE  48 83 64 24 20 00          and      qword ptr [rsp + 0x20], 0
001800003C4  0003C4  45 33 c9                   xor      r9d, r9d
001800003C7  0003C7  45 33 c0                   xor      r8d, r8d
001800003CA  0003CA  ba 0b 00 ff ff             mov      edx, 0xffff000b
001800003CF  0003CF  b9 02 00 00 40             mov      ecx, 0x40000002
```

### OememDxeCore CMOS pair

SHA-256 `eaded645b2456bbd26c453a3ef1ea5e676d7c7c4610306e73b0aabeda2a0dd99`. Function entry `0x180003FB4`, file offset `0x3FB4`.

```text
VA           offset  bytes                      instruction
; Compare CMOS index 0x4E with 0x77, then 0x4F with 0x88.
00180003FB8  003FB8  b9 70 00 00 00             mov      ecx, 0x70
00180003FBD  003FBD  b2 4e                      mov      dl, 0x4e
00180003FBF  003FBF  e8 5c 8e 00 00             call     0x18000ce20
00180003FC4  003FC4  b9 71 00 00 00             mov      ecx, 0x71
00180003FC9  003FC9  e8 12 8e 00 00             call     0x18000cde0
00180003FCE  003FCE  3c 77                      cmp      al, 0x77
00180003FD0  003FD0  75 1e                      jne      0x180003ff0
00180003FD2  003FD2  b9 70 00 00 00             mov      ecx, 0x70
00180003FD7  003FD7  b2 4f                      mov      dl, 0x4f
00180003FD9  003FD9  e8 42 8e 00 00             call     0x18000ce20
00180003FDE  003FDE  b9 71 00 00 00             mov      ecx, 0x71
00180003FE3  003FE3  e8 f8 8d 00 00             call     0x18000cde0
00180003FE8  003FE8  3c 88                      cmp      al, 0x88
00180003FEA  003FEA  75 04                      jne      0x180003ff0
...
; Independent function at 0x180003FF8 clears each byte via I/O 0x70/0x71.
00180003FFC  003FFC  b9 70 00 00 00             mov      ecx, 0x70
00180004001  004001  b2 4e                      mov      dl, 0x4e
00180004003  004003  e8 18 8e 00 00             call     0x18000ce20
00180004008  004008  b9 71 00 00 00             mov      ecx, 0x71
0018000400D  00400D  33 d2                      xor      edx, edx
0018000400F  00400F  e8 0c 8e 00 00             call     0x18000ce20
00180004014  004014  b9 70 00 00 00             mov      ecx, 0x70
00180004019  004019  b2 4f                      mov      dl, 0x4f
0018000401B  00401B  e8 00 8e 00 00             call     0x18000ce20
00180004020  004020  b9 71 00 00 00             mov      ecx, 0x71
00180004025  004025  33 d2                      xor      edx, edx
00180004027  004027  48 83 c4 28                add      rsp, 0x28
0018000402B  00402B  e9 f0 8d 00 00             jmp      0x18000ce20
```

### OememSmiCore CMOS pair

SHA-256 `cd81092e0d6a6398f6eab806ce804995cd08f3da9bec81beed3ebc99f60d9c89`. Function entry `0x1800058D4`, file offset `0x58D4`.

```text
VA           offset  bytes                      instruction
; Set the two CMOS markers before the HpLoadDefaultRequest path.
001800058DD  0058DD  b2 77                      mov      dl, 0x77
001800058DF  0058DF  b1 4e                      mov      cl, 0x4e
001800058E1  0058E1  c6 44 24 40 02             mov      byte ptr [rsp + 0x40], 2
001800058E6  0058E6  c6 05 2b 4a 00 00 01       mov      byte ptr [rip + 0x4a2b], 1
001800058ED  0058ED  e8 4a aa ff ff             call     0x18000033c
001800058F2  0058F2  b2 88                      mov      dl, 0x88
001800058F4  0058F4  b1 4f                      mov      cl, 0x4f
001800058F6  0058F6  e8 41 aa ff ff             call     0x18000033c
...
; Helper at 0x18000033C sends the provided index and byte through CMOS I/O.
00180000344  000344  8a d1                      mov      dl, cl
00180000346  000346  b9 70 00 00 00             mov      ecx, 0x70
0018000034B  00034B  e8 00 66 00 00             call     0x180006950
00180000350  000350  b9 71 00 00 00             mov      ecx, 0x71
00180000355  000355  8a d3                      mov      dl, bl
00180000357  000357  48 83 c4 20                add      rsp, 0x20
0018000035B  00035B  5b                         pop      rbx
0018000035C  00035C  e9 ef 65 00 00             jmp      0x180006950
```

### SBPEI outer copy 34

SHA-256 `006e2c3bd8a37fe1ed2885a4ec2080a6d23a1c60edb5f39ded4b7049f228f2d4`. Function entry `0xFFED7313`, file offset `0x263`.

```text
VA           offset  bytes                      instruction
; Indexed RMW with computed data port = index port + 1 and mask/value from the table.
000FFED731B  00026B  bf 35 0a 00 00             mov      edi, 0xa35
000FFED7320  000270  57                         push     edi
000FFED7321  000271  e8 51 0c 00 00             call     0xffed7f77
000FFED7326  000276  8d 77 01                   lea      esi, [edi + 1]
000FFED7329  000279  56                         push     esi
000FFED732A  00027A  e8 41 0c 00 00             call     0xffed7f70
000FFED732F  00027F  22 45 0c                   and      al, byte ptr [ebp + 0xc]
000FFED7332  000282  ff 75 08                   push     dword ptr [ebp + 8]
000FFED7335  000285  0a 45 10                   or       al, byte ptr [ebp + 0x10]
000FFED7338  000288  57                         push     edi
000FFED7339  000289  88 45 0c                   mov      byte ptr [ebp + 0xc], al
000FFED733C  00028C  e8 36 0c 00 00             call     0xffed7f77
000FFED7341  000291  ff 75 0c                   push     dword ptr [ebp + 0xc]
000FFED7344  000294  56                         push     esi
000FFED7345  000295  e8 2d 0c 00 00             call     0xffed7f77
...
; Fixed epilogue after the table writes only indices 0x00 and 0x06 in HWM space.
000FFED7447  000397  6a 00                      push     0
000FFED7449  000399  bf 35 0a 00 00             mov      edi, 0xa35
000FFED744E  00039E  57                         push     edi
000FFED744F  00039F  e8 23 0b 00 00             call     0xffed7f77
000FFED7454  0003A4  6a 13                      push     0x13
000FFED7456  0003A6  8d 77 01                   lea      esi, [edi + 1]
000FFED7459  0003A9  56                         push     esi
000FFED745A  0003AA  e8 18 0b 00 00             call     0xffed7f77
000FFED745F  0003AF  6a 06                      push     6
000FFED7461  0003B1  57                         push     edi
000FFED7462  0003B2  e8 10 0b 00 00             call     0xffed7f77
000FFED7467  0003B7  6a 00                      push     0
000FFED7469  0003B9  56                         push     esi
000FFED746A  0003BA  e8 08 0b 00 00             call     0xffed7f77
```

SBPEI profile entries 1, 102, 154, 191, 194 and 198 (zero-based). Offsets are relative to the extracted module. Bytes are index, mask, value.

```text
2240  2243: 06 9f 00    2372: 06 9f 40    240E: 4c 00 7f    247D: 06 00 00    2486: 06 00 40    2492: 06 00 00
24B0  24B3: 06 9f 00    25E2: 06 9f 40    267E: 4c 00 7f    26ED: 06 00 00    26F6: 06 00 40    2702: 06 00 00
2720  2723: 06 9f 00    2852: 06 9f 40    28EE: 4c 00 7f    295D: 06 00 00    2966: 06 00 40    2972: 06 00 00
```

