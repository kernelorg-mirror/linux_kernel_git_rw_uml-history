#ifndef __UM_A_OUT_H
#define __UM_A_OUT_H

#include "asm/arch/a.out.h"

#undef STACK_TOP

extern unsigned long stacksizelim;

#define STACK_TOP (TASK_SIZE - (stacksizelim * (NESTING + 1)))

#endif
