#ifndef __UM_A_OUT_H
#define __UM_A_OUT_H

#include "asm/arch/a.out.h"

#undef STACK_TOP

extern unsigned long stacksizelim;

extern int honeypot;

#define STACK_ROOM (honeypot ? (0) : (stacksizelim * (NESTING + 1)))

#define STACK_TOP (TASK_SIZE - STACK_ROOM)

#endif
