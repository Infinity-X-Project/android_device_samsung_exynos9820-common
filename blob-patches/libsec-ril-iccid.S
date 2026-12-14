// Source of the libsec-ril ICCID patch applied by extract-files.py
// (SEC_RIL_ICCID_PATCH), for the stock A556EXXSJEZK2 vendor/lib64/libsec-ril.so.
//
// The addresses are fixed virtual addresses of that exact blob (file offset ==
// address in the text segment); this file is documentation and is not built.
// Assembled with keystone as AArch64 at 0x535cc0 and checked with capstone.
//
// Why: the A55 blob dropped the ICCID (0x0c) and SIM info (0x13) notifications
// of the SIM IPC group that the Exynos 9820 modem firmware still sends, and
// takes the ICCID only from the slot status message (0x17), so SimManager never
// learns the ICCID. See the comment above SEC_RIL_ICCID_PATCH.
//
// Layout of the stock blob used below:
//   0x3f9e80  IpcProtocol41Sim::GetRxData(char*, int, int&, RegistrantType&)
//   0x334cd0  SimManager::HandleEvent(Message&)
//   0x3266f0  first ModemProxy::RegisterForEvent call in SimManager::Initialize()
//   0x32a730  SimManager::OnSimICCID(int, SimICCID*)
//   0x524500  operator new(unsigned long)@plt
//   0x531f90  SimICCID::SimICCID(int, char*)@plt
//   0x531fa0  SimICCID::BbyteToHexadecimalStringLittleEndian(uchar*, int, char*, int*)@plt
//   0x525180  ModemProxy::RegisterForEvent(RegistrantType, Handler*, int)@plt
//   0x535cc0  zero padding behind .text (inside the r-x mapping, 0x340 bytes)
//
// RegistrantType 0xc8 and SimManager event 0x154 are unused by the A55.

// ---- hook sites (4 bytes each) --------------------------------------------
//   0x3f9e80: cbz x1, 0x3f9ea8   ->  b   rx_hook
//   0x334cd0: stp x29, x30, [sp, #-0x20]!   ->  b   he_hook
//   0x3266f0: bl RegisterForEvent            ->  bl  reg_hook

// ---- cave at 0x535cc0 ------------------------------------------------------

// GetRxData(this=x0, msg=x1, len=w2, x3, type=x4): handle sub-command 0x0c
// (ICCID notification) and 0x13 (SIM info), everything else goes on to the
// original code. Returns the SimICCID for the registrant or NULL.
rx_hook:
    cbnz  x1, rx_go
    b     0x3f9ea8                  // original: return NULL
rx_go:
    ldrb  w8, [x1, #5]              // sub-command
    cmp   w8, #0xc
    b.eq  rx_noti
    cmp   w8, #0x13
    b.eq  rx_siminfo
    b     0x3f9e84                  // not ours: rest of the original
rx_siminfo:
    ldrb  w8, [x1, #6]              // message type, 3 = notification
    cmp   w8, #3
    b.ne  rx_null
    ldrb  w9, [x1, #0x29]           // iccid_len
    cbz   w9, rx_null               // no ICCID in this one, ignore it
    add   x10, x1, #0x2a            // iccid bytes
    b     rx_common
rx_noti:
    ldrb  w8, [x1, #6]
    cmp   w8, #3
    b.ne  rx_null
    ldrb  w9, [x1, #7]              // iccid_len (0 clears the ICCID)
    add   x10, x1, #8               // iccid bytes
rx_common:
    stp   x29, x30, [sp, #-0x30]!
    mov   x29, sp
    stp   x20, x19, [sp, #0x10]
    str   x21, [sp, #0x20]
    mov   w19, w9
    mov   x20, x10
    mov   w8, #0xc8                 // RegistrantType of the new notification
    str   w8, [x4]
    mov   w0, #0x138                // sizeof(SimICCID)
    bl    0x524500                  // operator new
    mov   x21, x0
    mov   w1, w19
    mov   x2, x20
    bl    0x531f90                  // SimICCID::SimICCID(len, bytes)
    mov   x0, x20
    mov   w1, w19
    add   x2, x21, #0x38            // SimICCID::mIccid string
    add   x3, x21, #0x34            // its length
    bl    0x531fa0                  // BCD (little endian) -> hex string
    mov   x0, x21
    ldr   x21, [sp, #0x20]
    ldp   x20, x19, [sp, #0x10]
    ldp   x29, x30, [sp], #0x30
    ret
rx_null:
    mov   x0, xzr
    ret

// SimManager::HandleEvent(this=x0, msg=x1): event 0x154 -> OnSimICCID(slot, obj)
he_hook:
    ldr   w9, [x1, #0x4c]           // event id
    cmp   w9, #0x154
    b.ne  he_orig
    stp   x29, x30, [sp, #-0x10]!
    mov   x29, sp
    ldr   x2, [x1, #0x50]           // the SimICCID
    ldr   w1, [x0, #0x3c]           // SimManager slot
    bl    0x32a730                  // SimManager::OnSimICCID
    mov   w0, #1
    ldp   x29, x30, [sp], #0x10
    ret
he_orig:
    stp   x29, x30, [sp, #-0x20]!   // the instruction replaced by the hook
    b     0x334cd4

// Wraps the first RegisterForEvent call of SimManager::Initialize(): x0 =
// ModemProxy, x2 = SimManager. Registers 0xc8 -> event 0x154 and then does the
// original registration.
reg_hook:
    stp   x29, x30, [sp, #-0x30]!
    mov   x29, sp
    stp   x0, x1, [sp, #0x10]
    stp   x2, x3, [sp, #0x20]
    mov   w1, #0xc8
    mov   w3, #0x154
    bl    0x525180
    ldp   x0, x1, [sp, #0x10]
    ldp   x2, x3, [sp, #0x20]
    ldp   x29, x30, [sp], #0x30
    b     0x525180
