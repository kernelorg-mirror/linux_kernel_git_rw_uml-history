/* 
 * Copyright (C) 2000, 2001, 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __FRAME_I386_H
#define __FRAME_I386_H

/* This figures out where on the stack the SA_RESTORER function address
 * is stored.  For i386, it's the signal handler return address, so it's
 * located next to the frame pointer.
 * This is inlined, so __builtin_frame_address(0) is correct.  Otherwise,
 * it would have to be __builtin_frame_address(1).
 */

static inline unsigned long frame_restorer(void)
{
	unsigned long *fp;

	fp = __builtin_frame_address(0);
	return((unsigned long) (fp + 1));
}

/* Similarly, this returns the value of sp when the handler was first
 * entered.  This is used to calculate the proper sp when delivering
 * signals.
 */

static inline unsigned long frame_sp(void)
{
	unsigned long *fp;

	fp = __builtin_frame_address(0);
	return((unsigned long) (fp + 1));
}

#endif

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
