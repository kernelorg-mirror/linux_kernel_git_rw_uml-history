#ifndef __UM_TIMEX_H
#define __UM_TIMEX_H

#include "linux/time.h"

typedef unsigned long cycles_t;

static inline cycles_t get_cycles (void)
{
	return 0;
}

#endif
