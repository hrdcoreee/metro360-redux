#pragma once

#include <ppcintrinsics.h>
#include "kernel_ext.h"

namespace metro360 {

#pragma optimize("", off)
__declspec(noinline) inline void PpcIcbi(const void* addr) {
    (void)addr;
    // icbi 0, r3  (addr is passed in r3)
    __emit(0x7C001FACu);
}
#pragma optimize("", on)

inline void FlushIcache(void* addr, size_t len) {
    const ULONG_PTR start = reinterpret_cast<ULONG_PTR>(addr) & ~static_cast<ULONG_PTR>(0x7F);
    const ULONG_PTR end = (reinterpret_cast<ULONG_PTR>(addr) + len + 0x7F) & ~static_cast<ULONG_PTR>(0x7F);
    for (ULONG_PTR p = start; p < end; p += 0x80) {
        __dcbst(0, reinterpret_cast<void*>(p));
    }
    __sync();
    for (ULONG_PTR p = start; p < end; p += 0x80) {
        PpcIcbi(reinterpret_cast<const void*>(p));
    }
    // isync
    __emit(0x4C00012Cu);
}

inline bool VerifyWords(ULONG addr, const ULONG* expected, size_t count) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr))) {
        return false;
    }
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr + static_cast<ULONG>(count * 4 - 1)))) {
        return false;
    }
    const volatile ULONG* p = reinterpret_cast<const volatile ULONG*>(addr);
    for (size_t i = 0; i < count; ++i) {
        if (p[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

inline bool WriteU32(ULONG addr, ULONG value) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr))) {
        return false;
    }
    volatile ULONG* p = reinterpret_cast<volatile ULONG*>(addr);
    *p = value;
    FlushIcache(reinterpret_cast<void*>(addr), 4);
    return true;
}

inline bool WriteWords(ULONG addr, const ULONG* values, size_t count) {
    if (count == 0 || !values) {
        return false;
    }
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr)) ||
        !MmIsAddressValid(reinterpret_cast<void*>(addr + static_cast<ULONG>(count * 4 - 1)))) {
        return false;
    }
    volatile ULONG* p = reinterpret_cast<volatile ULONG*>(addr);
    for (size_t i = 0; i < count; ++i) {
        p[i] = values[i];
    }
    FlushIcache(reinterpret_cast<void*>(addr), count * 4);
    return true;
}

inline bool VerifyBytes4(ULONG addr, const BYTE expected[4]) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr)) ||
        !MmIsAddressValid(reinterpret_cast<void*>(addr + 3))) {
        return false;
    }
    const volatile BYTE* p = reinterpret_cast<const volatile BYTE*>(addr);
    for (int i = 0; i < 4; ++i) {
        if (p[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

inline bool WriteBytes4(ULONG addr, const BYTE patch[4]) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr)) ||
        !MmIsAddressValid(reinterpret_cast<void*>(addr + 3))) {
        return false;
    }
    volatile BYTE* p = reinterpret_cast<volatile BYTE*>(addr);
    for (int i = 0; i < 4; ++i) {
        p[i] = patch[i];
    }
    FlushIcache(reinterpret_cast<void*>(addr), 4);
    return true;
}

inline void EmitLoadAbsReg(ULONG*& out, ULONG reg, ULONG value) {
    const ULONG hi = (value >> 16) & 0xFFFF;
    const ULONG lo = value & 0xFFFF;
    // lis rD, hi  (addis rD, 0, hi)
    *out++ = 0x3C000000u | (reg << 21) | hi;
    // ori rD, rD, lo
    *out++ = 0x60000000u | (reg << 21) | (reg << 16) | lo;
}

inline void EmitJumpViaReg(ULONG*& out, ULONG reg, ULONG target) {
    EmitLoadAbsReg(out, reg, target);
    // mtctr reg
    *out++ = 0x7C0903A6u | (reg << 21);
    // bctr
    *out++ = 0x4E800420u;
}

inline void EmitCallViaReg(ULONG*& out, ULONG reg, ULONG target) {
    EmitLoadAbsReg(out, reg, target);
    // mtctr reg
    *out++ = 0x7C0903A6u | (reg << 21);
    // bctrl
    *out++ = 0x4E800421u;
}

// Installs a 4-instruction absolute detour at `target` using an executable .text trampoline buffer.
// Relocates any PC-relative `bl` within the 4 prologue instructions using r11 (preserving r12).
// Jumps back to target+16 using r12 (preserving r11 if the prologue loaded it).
inline bool InstallDetour4(
    ULONG target,
    const ULONG expected[4],
    void* hook_fn,
    void* stub_fn,
    size_t stub_max_words
) {
    if (!VerifyWords(target, expected, 4)) {
        return false;
    }

    ULONG* stub = reinterpret_cast<ULONG*>(stub_fn);
    ULONG* cur = stub;
    ULONG* end = stub + stub_max_words;

    for (int i = 0; i < 4; ++i) {
        const ULONG insn = expected[i];
        const ULONG insn_addr = target + static_cast<ULONG>(i * 4);
        // Check for PC-relative `bl` (opcode 18, AA=0, LK=1)
        if ((insn & 0xFC000003u) == 0x48000001u) {
            if (cur + 4 >= end) {
                return false;
            }
            LONG disp = static_cast<LONG>(insn & 0x03FFFFFCu);
            if (disp & 0x02000000) {
                disp |= static_cast<LONG>(0xFC000000u);
            }
            const ULONG dest = static_cast<ULONG>(static_cast<LONG>(insn_addr) + disp);
            EmitCallViaReg(cur, 11, dest);
        } else {
            if (cur + 1 >= end) {
                return false;
            }
            *cur++ = insn;
        }
    }

    if (cur + 4 > end) {
        return false;
    }
    EmitJumpViaReg(cur, 12, target + 16);
    FlushIcache(stub, static_cast<size_t>(cur - stub) * 4);

    // Patch target with 4-word jump to hook_fn using r11.
    ULONG patch[4];
    ULONG* pp = patch;
    EmitJumpViaReg(pp, 11, reinterpret_cast<ULONG>(hook_fn));

    volatile ULONG* dst = reinterpret_cast<volatile ULONG*>(target);
    for (int i = 0; i < 4; ++i) {
        dst[i] = patch[i];
    }
    FlushIcache(reinterpret_cast<void*>(target), 16);
    return true;
}

}  // namespace metro360
