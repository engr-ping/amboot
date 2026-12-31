/*
 * amboot (auto mcu bootloader) - compiler abstraction.
 *
 * All compiler-specific attributes are concentrated here so that the
 * platform-independent code remains free of compiler extensions.  This is a
 * documented deviation from a strict MISRA-C:2012 interpretation.
 */
#ifndef AMBOOT_COMPILER_H
#define AMBOOT_COMPILER_H

#if defined(__GNUC__) || defined(__clang__)
#if defined(__APPLE__)
/* Mach-O section specifiers require a segment and section separated by a
 * comma.  Host simulation only needs the symbol, not the target placement. */
#define AMBOOT_SECTION(name)     __attribute__((section("__DATA," name)))
#else
#define AMBOOT_SECTION(name)     __attribute__((section(name)))
#endif
#define AMBOOT_WEAK              __attribute__((weak))
#define AMBOOT_USED              __attribute__((used))
#define AMBOOT_PACKED            __attribute__((packed))
#define AMBOOT_ALIGN(n)          __attribute__((aligned(n)))
#define AMBOOT_NORETURN          __attribute__((noreturn))
#define AMBOOT_NAKED            __attribute__((naked))
#define AMBOOT_INLINE            static inline
#else
#error "amboot (auto mcu bootloader) requires a GCC-compatible compiler (GCC or Clang)"
#endif

#endif /* AMBOOT_COMPILER_H */
