#ifndef __UM_A_OUT_H
#define __UM_A_OUT_H

#include "asm/arch/a.out.h"

#undef STACK_TOP

#define STACK_TOP (TASK_SIZE - 0x10000000)

#endif
