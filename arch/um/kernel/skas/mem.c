/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/config.h"
#include "linux/mm.h"
#include "mem_user.h"

#ifdef CONFIG_HOST_2G_2G
#define TOP 0x80000000
#else
#define TOP 0xc0000000
#endif

#define SIZE ((CONFIG_KERNEL_HALF_GIGS) * 0x20000000)
#define START (TOP - SIZE)

unsigned long set_task_sizes_skas(int arg, unsigned long *host_size_out, 
				  unsigned long *task_size_out)
{
	/* Round up to the nearest 4M */
	*host_size_out = ROUND_4M((unsigned long) &arg);
	*task_size_out = *host_size_out;
	return(START);
}

struct page *arch_validate_skas(struct page *page, int mask, int order)
{
	return(page);
}

/*
 * Overrides for Emacs so that we follow Linus's tabbing style.
 * Emacs will notice this stuff at the end of the file and automatically
 * adjust the settings for this buffer only.  This must remain at the end
 * of the file.
 * ---------------------------------------------------------------------------
 * Local variables:
 * c-file-style: "linux"
 * End:
 */
