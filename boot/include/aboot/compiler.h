/*
 * aboot - compiler abstraction.
 *
 * All compiler-specific attributes are concentrated here so that the
 * platform-independent code remains free of compiler extensions.  This is a
 * documented deviation from a strict MISRA-C:2012 interpretation.
 */
#ifndef ABOOT_COMPILER_H
#define ABOOT_COMPILER_H

#if defined(__GNUC__) || defined(__clang__)
#if defined(__APPLE__)
/* Mach-O section specifiers require a segment and section separated by a
 * comma.  Host simulation only needs the symbol, not the target placement. */
#define ABOOT_SECTION(name)     __attribute__((section("__DATA," name)))
#else
#define ABOOT_SECTION(name)     __attribute__((section(name)))
#endif
#define ABOOT_WEAK              __attribute__((weak))
#define ABOOT_USED              __attribute__((used))
#define ABOOT_PACKED            __attribute__((packed))
#define ABOOT_ALIGN(n)          __attribute__((aligned(n)))
#define ABOOT_NORETURN          __attribute__((noreturn))
#define ABOOT_INLINE            static inline
#else
#error "aboot requires a GCC-compatible compiler (GCC or Clang)"
#endif

#endif /* ABOOT_COMPILER_H */
