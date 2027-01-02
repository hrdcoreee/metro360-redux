#pragma once

#include <stdint.h>
#include <stddef.h>
#include "kernel_ext.h"

namespace metro360 {

inline void FlushIcache(void* addr, size_t len) {
    const uintptr_t start = reinterpret_cast<uintptr_t>(addr) & ~static_cast<uintptr_t>(0x7F);
    const uintptr_t end = (reinterpret_cast<uintptr_t>(addr) + len + 0x7F) & ~static_cast<uintptr_t>(0x7F);
    for (uintptr_t p = start; p < end; p += 0x80) {
        __asm__ volatile("dcbst 0, %0" : : "r"(p) : "memory");
    }
    __asm__ volatile("sync" : : : "memory");
    for (uintptr_t p = start; p < end; p += 0x80) {
        __asm__ volatile("icbi 0, %0" : : "r"(p) : "memory");
    }
    __asm__ volatile("isync" : : : "memory");
}

inline bool VerifyWords(uint32_t addr, const uint32_t* expected, size_t count) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr))) {
        return false;
    }
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr + static_cast<uint32_t>(count * 4 - 1)))) {
        return false;
    }
    const volatile uint32_t* p = reinterpret_cast<const volatile uint32_t*>(addr);
    for (size_t i = 0; i < count; ++i) {
        if (p[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

inline bool WriteU32(uint32_t addr, uint32_t value) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr))) {
        return false;
    }
    volatile uint32_t* p = reinterpret_cast<volatile uint32_t*>(addr);
    *p = value;
    FlushIcache(reinterpret_cast<void*>(addr), 4);
    return true;
}

inline bool WriteWords(uint32_t addr, const uint32_t* values, size_t count) {
    if (count == 0 || !values) {
        return false;
    }
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr)) ||
        !MmIsAddressValid(reinterpret_cast<void*>(addr + static_cast<uint32_t>(count * 4 - 1)))) {
        return false;
    }
    volatile uint32_t* p = reinterpret_cast<volatile uint32_t*>(addr);
    for (size_t i = 0; i < count; ++i) {
        p[i] = values[i];
    }
    FlushIcache(reinterpret_cast<void*>(addr), count * 4);
    return true;
}

inline bool VerifyBytes4(uint32_t addr, const uint8_t expected[4]) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr)) ||
        !MmIsAddressValid(reinterpret_cast<void*>(addr + 3))) {
        return false;
    }
    const volatile uint8_t* p = reinterpret_cast<const volatile uint8_t*>(addr);
    for (int i = 0; i < 4; ++i) {
        if (p[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

inline bool WriteBytes4(uint32_t addr, const uint8_t patch[4]) {
    if (!MmIsAddressValid(reinterpret_cast<void*>(addr)) ||
        !MmIsAddressValid(reinterpret_cast<void*>(addr + 3))) {
        return false;
    }
    volatile uint8_t* p = reinterpret_cast<volatile uint8_t*>(addr);
    for (int i = 0; i < 4; ++i) {
        p[i] = patch[i];
    }
    FlushIcache(reinterpret_cast<void*>(addr), 4);
    return true;
}

inline void EmitLoadAbsReg(uint32_t*& out, uint32_t reg, uint32_t value) {
    const uint32_t hi = (value >> 16) & 0xFFFFu;
    const uint32_t lo = value & 0xFFFFu;
    // lis rD, hi  (addis rD, 0, hi)
    *out++ = 0x3C000000u | (reg << 21) | hi;
    // ori rD, rD, lo
    *out++ = 0x60000000u | (reg << 21) | (reg << 16) | lo;
}

inline void EmitJumpViaReg(uint32_t*& out, uint32_t reg, uint32_t target) {
    EmitLoadAbsReg(out, reg, target);
    // mtctr reg
    *out++ = 0x7C0903A6u | (reg << 21);
    // bctr
    *out++ = 0x4E800420u;
}

inline void EmitCallViaReg(uint32_t*& out, uint32_t reg, uint32_t target) {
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
    uint32_t target,
    const uint32_t expected[4],
    void* hook_fn,
    void* stub_fn,
    size_t stub_max_words
) {
    if (!VerifyWords(target, expected, 4)) {
        return false;
    }

    uint32_t* stub = reinterpret_cast<uint32_t*>(stub_fn);
    uint32_t* cur = stub;
    uint32_t* end = stub + stub_max_words;

    for (int i = 0; i < 4; ++i) {
        const uint32_t insn = expected[i];
        const uint32_t insn_addr = target + static_cast<uint32_t>(i * 4);
        // Check for PC-relative `bl` (opcode 18, AA=0, LK=1)
        if ((insn & 0xFC000003u) == 0x48000001u) {
            if (cur + 4 >= end) {
                return false;
            }
            int32_t disp = static_cast<int32_t>(insn & 0x03FFFFFCu);
            if (disp & 0x02000000) {
                disp |= static_cast<int32_t>(0xFC000000u);
            }
            const uint32_t dest = static_cast<uint32_t>(static_cast<int32_t>(insn_addr) + disp);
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
    uint32_t patch[4];
    uint32_t* pp = patch;
    EmitJumpViaReg(pp, 11, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(hook_fn)));

    volatile uint32_t* dst = reinterpret_cast<volatile uint32_t*>(target);
    for (int i = 0; i < 4; ++i) {
        dst[i] = patch[i];
    }
    FlushIcache(reinterpret_cast<void*>(target), 16);
    return true;
}

}  // namespace metro360
