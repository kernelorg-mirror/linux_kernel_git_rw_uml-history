#ifndef __UM_PAGE_H
#define __UM_PAGE_H

struct page;

#include "asm/arch/page.h"

#undef BUG
#undef PAGE_BUG
#undef PAGE_OFFSET
#undef MAP_NR
#undef __pa
#undef __va

#ifndef __ASSEMBLY__

extern void stop(void);

#define BUG() do { \
	printk("kernel BUG at %s:%d!\n", __FILE__, __LINE__); \
	stop(); \
} while (0)

#define PAGE_BUG(page) do { \
	BUG(); \
} while (0)

#endif /* __ASSEMBLY__ */

extern unsigned long physmem;

#define PAGE_OFFSET     (physmem)
#define MAP_NR(addr)    ((((unsigned long)(addr)) - physmem) >> PAGE_SHIFT)

#define __va_space (8*1024*1024)

#define __pa(x)	((unsigned long) ((x) - (physmem)))
#define __va(x)	((void *) ((x) + (physmem)))

#endif
