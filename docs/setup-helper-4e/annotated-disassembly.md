# HP Iris-A8 Setup disassembly

Capstone x86-64 output from the original PE bytes. Addresses are preferred virtual addresses at image base `0x180000000`. The two helper listings include every instruction from entry to return. Port operations use the low 16 bits of the port argument.

## F.21

### Complete 0x4E helper at `0x1800018C4`

```text
0x1800018C4  48 89 5c 24 08            mov      qword ptr [rsp + 8], rbx ; Save nonvolatile RBX in the caller home area.
0x1800018C9  48 89 74 24 10            mov      qword ptr [rsp + 0x10], rsi ; Save nonvolatile RSI.
0x1800018CE  57                        push     rdi                     ; Save nonvolatile RDI.
0x1800018CF  48 83 ec 20               sub      rsp, 0x20               ; Reserve the callee home area for nested calls.
0x1800018D3  40 8a fa                  mov      dil, dl                 ; Keep the requested index (DL) in DIL.
0x1800018D6  8a d9                     mov      bl, cl                  ; Keep the full selector byte (CL) in BL.
0x1800018D8  b9 35 0a 00 00            mov      ecx, 0xa35              ; OUT port argument = HWM index.
0x1800018DD  b2 4e                     mov      dl, 0x4e                ; OUT value argument = HWM index 0x4E.
0x1800018DF  49 8b f0                  mov      rsi, r8                 ; Keep the out-pointer (R8) across calls.
0x1800018E2  e8 69 ea 00 00            call     0x180010350             ; OUT8(0xA35, 0x4E).
0x1800018E7  b9 36 0a 00 00            mov      ecx, 0xa36              ; IN port argument = HWM data.
0x1800018EC  e8 4f ea 00 00            call     0x180010340             ; AL = IN8(0xA36), the old 0x4E value.
0x1800018F1  b9 36 0a 00 00            mov      ecx, 0xa36              ; OUT port argument = HWM data.
0x1800018F6  24 f8                     and      al, 0xf8                ; Clear bits 2:0 of the old byte.
0x1800018F8  0a c3                     or       al, bl                  ; OR the entire selector byte. All direct calls pass zero.
0x1800018FA  8a d0                     mov      dl, al                  ; Move the new value into the OUT value argument.
0x1800018FC  e8 4f ea 00 00            call     0x180010350             ; OUT8(0xA36, new). This is the only HWM data write.
0x180001901  b9 35 0a 00 00            mov      ecx, 0xa35              ; OUT port argument = HWM index.
0x180001906  40 8a d7                  mov      dl, dil                 ; Recover requested register index into DL.
0x180001909  e8 42 ea 00 00            call     0x180010350             ; OUT8(0xA35, requested index).
0x18000190E  b9 36 0a 00 00            mov      ecx, 0xa36              ; IN port argument = HWM data.
0x180001913  e8 28 ea 00 00            call     0x180010340             ; AL = IN8(0xA36), the requested register value.
0x180001918  48 8b 5c 24 30            mov      rbx, qword ptr [rsp + 0x30] ; Restore RBX.
0x18000191D  44 0f b6 d8               movzx    r11d, al                ; Zero-extend AL into R11.
0x180001921  4c 89 1e                  mov      qword ptr [rsi], r11    ; Store the byte as a zero-extended 64-bit value at *out.
0x180001924  48 8b 74 24 38            mov      rsi, qword ptr [rsp + 0x38] ; Restore RSI.
0x180001929  48 83 c4 20               add      rsp, 0x20               ; Release stack space.
0x18000192D  5f                        pop      rdi                     ; Restore RDI.
0x18000192E  c3                        ret                              ; Return with AL holding the reading. No I/O in the epilogue.
```

### I/O wrappers

```text
0x180010340  66 8b d1                  mov      dx, cx                  ; Port number from CX.
0x180010343  ec                        in       al, dx                  ; Read a byte from DX.
0x180010344  c3                        ret                              ; Return with the byte in AL.
```

```text
0x180010350  8a c2                     mov      al, dl                  ; Byte value from DL.
0x180010352  66 8b d1                  mov      dx, cx                  ; Port number from CX.
0x180010355  ee                        out      dx, al                  ; Write AL to DX.
0x180010356  c3                        ret                              ; Return.
```

### Fan5 Speed handler

HII string ID `0x0482` and RPM format type 3. The two calls pass selector 0, first with DL=0x83 and then with DL=0x82. The high byte is shifted by 8 and ORed with the low byte. Count 0 or 0xFFFF yields 0. Otherwise the handler divides 1,350,000 by twice the count and saves the low 16 bits.

```text
0x180001BC8  40 53                     push     rbx
0x180001BCA  48 83 ec 20               sub      rsp, 0x20
0x180001BCE  b8 82 04 00 00            mov      eax, 0x482
0x180001BD3  48 8b d9                  mov      rbx, rcx
0x180001BD6  c6 41 02 03               mov      byte ptr [rcx + 2], 3
0x180001BDA  c6 41 0b 00               mov      byte ptr [rcx + 0xb], 0
0x180001BDE  66 89 01                  mov      word ptr [rcx], ax
0x180001BE1  4c 8d 44 24 30            lea      r8, [rsp + 0x30]
0x180001BE6  33 c9                     xor      ecx, ecx
0x180001BE8  b2 83                     mov      dl, 0x83
0x180001BEA  e8 d5 fc ff ff            call     0x1800018c4
0x180001BEF  4c 8d 44 24 38            lea      r8, [rsp + 0x38]
0x180001BF4  b2 82                     mov      dl, 0x82
0x180001BF6  33 c9                     xor      ecx, ecx
0x180001BF8  e8 c7 fc ff ff            call     0x1800018c4
0x180001BFD  48 8b 4c 24 30            mov      rcx, qword ptr [rsp + 0x30]
0x180001C02  48 c1 e1 08               shl      rcx, 8
0x180001C06  48 0b 4c 24 38            or       rcx, qword ptr [rsp + 0x38]
0x180001C0B  48 81 f9 ff ff 00 00      cmp      rcx, 0xffff
0x180001C12  74 1b                     je       0x180001c2f
0x180001C14  48 85 c9                  test     rcx, rcx
0x180001C17  74 16                     je       0x180001c2f
0x180001C19  48 03 c9                  add      rcx, rcx
0x180001C1C  33 d2                     xor      edx, edx
0x180001C1E  b8 70 99 14 00            mov      eax, 0x149970
0x180001C23  48 f7 f1                  div      rcx
0x180001C26  0f b7 c8                  movzx    ecx, ax
0x180001C29  48 89 4b 03               mov      qword ptr [rbx + 3], rcx
0x180001C2D  eb 05                     jmp      0x180001c34
0x180001C2F  48 83 63 03 00            and      qword ptr [rbx + 3], 0
0x180001C34  48 83 c4 20               add      rsp, 0x20
0x180001C38  5b                        pop      rbx
0x180001C39  c3                        ret
```

### Direct HWM read used for CPU and System Fan Speed

The caller provides the index in DL and the out-pointer in R8. This helper selects the requested index and then reads the data port.

```text
0x18000DF4C  40 53                     push     rbx
0x18000DF4E  48 83 ec 20               sub      rsp, 0x20
0x18000DF52  b9 35 0a 00 00            mov      ecx, 0xa35
0x18000DF57  49 8b d8                  mov      rbx, r8
0x18000DF5A  e8 f1 23 00 00            call     0x180010350
0x18000DF5F  b9 36 0a 00 00            mov      ecx, 0xa36
0x18000DF64  e8 d7 23 00 00            call     0x180010340
0x18000DF69  44 0f b6 d8               movzx    r11d, al
0x18000DF6D  4c 89 1b                  mov      qword ptr [rbx], r11
0x18000DF70  48 83 c4 20               add      rsp, 0x20
0x18000DF74  5b                        pop      rbx
0x18000DF75  c3                        ret
```

## F.35

### Complete 0x4E helper at `0x1800018F0`

```text
0x1800018F0  48 89 5c 24 08            mov      qword ptr [rsp + 8], rbx ; Save nonvolatile RBX in the caller home area.
0x1800018F5  48 89 74 24 10            mov      qword ptr [rsp + 0x10], rsi ; Save nonvolatile RSI.
0x1800018FA  57                        push     rdi                     ; Save nonvolatile RDI.
0x1800018FB  48 83 ec 20               sub      rsp, 0x20               ; Reserve the callee home area for nested calls.
0x1800018FF  40 8a fa                  mov      dil, dl                 ; Keep the requested index (DL) in DIL.
0x180001902  8a d9                     mov      bl, cl                  ; Keep the full selector byte (CL) in BL.
0x180001904  b9 35 0a 00 00            mov      ecx, 0xa35              ; OUT port argument = HWM index.
0x180001909  b2 4e                     mov      dl, 0x4e                ; OUT value argument = HWM index 0x4E.
0x18000190B  49 8b f0                  mov      rsi, r8                 ; Keep the out-pointer (R8) across calls.
0x18000190E  e8 9d ea 00 00            call     0x1800103b0             ; OUT8(0xA35, 0x4E).
0x180001913  b9 36 0a 00 00            mov      ecx, 0xa36              ; IN port argument = HWM data.
0x180001918  e8 83 ea 00 00            call     0x1800103a0             ; AL = IN8(0xA36), the old 0x4E value.
0x18000191D  b9 36 0a 00 00            mov      ecx, 0xa36              ; OUT port argument = HWM data.
0x180001922  24 f8                     and      al, 0xf8                ; Clear bits 2:0 of the old byte.
0x180001924  0a c3                     or       al, bl                  ; OR the entire selector byte. All direct calls pass zero.
0x180001926  8a d0                     mov      dl, al                  ; Move the new value into the OUT value argument.
0x180001928  e8 83 ea 00 00            call     0x1800103b0             ; OUT8(0xA36, new). This is the only HWM data write.
0x18000192D  b9 35 0a 00 00            mov      ecx, 0xa35              ; OUT port argument = HWM index.
0x180001932  40 8a d7                  mov      dl, dil                 ; Recover requested register index into DL.
0x180001935  e8 76 ea 00 00            call     0x1800103b0             ; OUT8(0xA35, requested index).
0x18000193A  b9 36 0a 00 00            mov      ecx, 0xa36              ; IN port argument = HWM data.
0x18000193F  e8 5c ea 00 00            call     0x1800103a0             ; AL = IN8(0xA36), the requested register value.
0x180001944  48 8b 5c 24 30            mov      rbx, qword ptr [rsp + 0x30] ; Restore RBX.
0x180001949  44 0f b6 d8               movzx    r11d, al                ; Zero-extend AL into R11.
0x18000194D  4c 89 1e                  mov      qword ptr [rsi], r11    ; Store the byte as a zero-extended 64-bit value at *out.
0x180001950  48 8b 74 24 38            mov      rsi, qword ptr [rsp + 0x38] ; Restore RSI.
0x180001955  48 83 c4 20               add      rsp, 0x20               ; Release stack space.
0x180001959  5f                        pop      rdi                     ; Restore RDI.
0x18000195A  c3                        ret                              ; Return with AL holding the reading. No I/O in the epilogue.
```

### I/O wrappers

```text
0x1800103A0  66 8b d1                  mov      dx, cx                  ; Port number from CX.
0x1800103A3  ec                        in       al, dx                  ; Read a byte from DX.
0x1800103A4  c3                        ret                              ; Return with the byte in AL.
```

```text
0x1800103B0  8a c2                     mov      al, dl                  ; Byte value from DL.
0x1800103B2  66 8b d1                  mov      dx, cx                  ; Port number from CX.
0x1800103B5  ee                        out      dx, al                  ; Write AL to DX.
0x1800103B6  c3                        ret                              ; Return.
```

### Fan5 Speed handler

HII string ID `0x0482` and RPM format type 3. The two calls pass selector 0, first with DL=0x83 and then with DL=0x82. The high byte is shifted by 8 and ORed with the low byte. Count 0 or 0xFFFF yields 0. Otherwise the handler divides 1,350,000 by twice the count and saves the low 16 bits.

```text
0x180001BF4  40 53                     push     rbx
0x180001BF6  48 83 ec 20               sub      rsp, 0x20
0x180001BFA  b8 82 04 00 00            mov      eax, 0x482
0x180001BFF  48 8b d9                  mov      rbx, rcx
0x180001C02  c6 41 02 03               mov      byte ptr [rcx + 2], 3
0x180001C06  c6 41 0b 00               mov      byte ptr [rcx + 0xb], 0
0x180001C0A  66 89 01                  mov      word ptr [rcx], ax
0x180001C0D  4c 8d 44 24 30            lea      r8, [rsp + 0x30]
0x180001C12  33 c9                     xor      ecx, ecx
0x180001C14  b2 83                     mov      dl, 0x83
0x180001C16  e8 d5 fc ff ff            call     0x1800018f0
0x180001C1B  4c 8d 44 24 38            lea      r8, [rsp + 0x38]
0x180001C20  b2 82                     mov      dl, 0x82
0x180001C22  33 c9                     xor      ecx, ecx
0x180001C24  e8 c7 fc ff ff            call     0x1800018f0
0x180001C29  48 8b 4c 24 30            mov      rcx, qword ptr [rsp + 0x30]
0x180001C2E  48 c1 e1 08               shl      rcx, 8
0x180001C32  48 0b 4c 24 38            or       rcx, qword ptr [rsp + 0x38]
0x180001C37  48 81 f9 ff ff 00 00      cmp      rcx, 0xffff
0x180001C3E  74 1b                     je       0x180001c5b
0x180001C40  48 85 c9                  test     rcx, rcx
0x180001C43  74 16                     je       0x180001c5b
0x180001C45  48 03 c9                  add      rcx, rcx
0x180001C48  33 d2                     xor      edx, edx
0x180001C4A  b8 70 99 14 00            mov      eax, 0x149970
0x180001C4F  48 f7 f1                  div      rcx
0x180001C52  0f b7 c8                  movzx    ecx, ax
0x180001C55  48 89 4b 03               mov      qword ptr [rbx + 3], rcx
0x180001C59  eb 05                     jmp      0x180001c60
0x180001C5B  48 83 63 03 00            and      qword ptr [rbx + 3], 0
0x180001C60  48 83 c4 20               add      rsp, 0x20
0x180001C64  5b                        pop      rbx
0x180001C65  c3                        ret
```

### Direct HWM read used for CPU and System Fan Speed

The caller provides the index in DL and the out-pointer in R8. This helper selects the requested index and then reads the data port.

```text
0x18000DFB0  40 53                     push     rbx
0x18000DFB2  48 83 ec 20               sub      rsp, 0x20
0x18000DFB6  b9 35 0a 00 00            mov      ecx, 0xa35
0x18000DFBB  49 8b d8                  mov      rbx, r8
0x18000DFBE  e8 ed 23 00 00            call     0x1800103b0
0x18000DFC3  b9 36 0a 00 00            mov      ecx, 0xa36
0x18000DFC8  e8 d3 23 00 00            call     0x1800103a0
0x18000DFCD  44 0f b6 d8               movzx    r11d, al
0x18000DFD1  4c 89 1b                  mov      qword ptr [rbx], r11
0x18000DFD4  48 83 c4 20               add      rsp, 0x20
0x18000DFD8  5b                        pop      rbx
0x18000DFD9  c3                        ret
```


## Direct CPU tachometer conversion

### F.21

After the reads of 0x19 and 0x0E, RBX holds the combined count. The three invalid cases branch to an EAX zeroing instruction. The divide uses the same constant as Fan5.

```text
0x0018000dfd1  49 0b db                  or       rbx, r11
0x0018000dfd4  48 81 fb ff ff 00 00      cmp      rbx, 0xffff
0x0018000dfdb  74 1e                     je       0x18000dffb
0x0018000dfdd  48 81 fb ff 0f 00 00      cmp      rbx, 0xfff
0x0018000dfe4  74 15                     je       0x18000dffb
0x0018000dfe6  48 85 db                  test     rbx, rbx
0x0018000dfe9  74 10                     je       0x18000dffb
0x0018000dfeb  48 8d 0c 1b               lea      rcx, [rbx + rbx]
0x0018000dfef  33 d2                     xor      edx, edx
0x0018000dff1  b8 70 99 14 00            mov      eax, 0x149970
0x0018000dff6  48 f7 f1                  div      rcx
0x0018000dff9  eb 02                     jmp      0x18000dffd
0x0018000dffb  33 c0                     xor      eax, eax
```

### F.35

After the reads of 0x19 and 0x0E, RBX holds the combined count. The three invalid cases branch to an EAX zeroing instruction. The divide uses the same constant as Fan5.

```text
0x0018000e035  49 0b db                  or       rbx, r11
0x0018000e038  48 81 fb ff ff 00 00      cmp      rbx, 0xffff
0x0018000e03f  74 1e                     je       0x18000e05f
0x0018000e041  48 81 fb ff 0f 00 00      cmp      rbx, 0xfff
0x0018000e048  74 15                     je       0x18000e05f
0x0018000e04a  48 85 db                  test     rbx, rbx
0x0018000e04d  74 10                     je       0x18000e05f
0x0018000e04f  48 8d 0c 1b               lea      rcx, [rbx + rbx]
0x0018000e053  33 d2                     xor      edx, edx
0x0018000e055  b8 70 99 14 00            mov      eax, 0x149970
0x0018000e05a  48 f7 f1                  div      rcx
0x0018000e05d  eb 02                     jmp      0x18000e061
0x0018000e05f  33 c0                     xor      eax, eax
```
