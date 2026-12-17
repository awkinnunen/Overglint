/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Compile the original DSP as C, including its private port implementation. */
#if defined(_MSC_VER) && !defined(__clang__)
#define restrict __restrict
#endif
#include "../overglint.c"
