#ifndef __UM_PTRACE_H
#define __UM_PTRACE_H

#include "asm/current.h"

#define pt_regs pt_regs_i386

#include "asm/arch/ptrace.h"

#undef pt_regs
#undef user_mode
#undef instruction_pointer

struct pt_regs { int foo; };

#define user_mode(regs) ((current)->thread.tracing)

#endif
