/* 
 * Copyright (C) 2001 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __UML_SIGCONTEXT_H__
#define __UML_SIGCONTEXT_H__

extern int copy_sigcontext_to_user(void *sc, struct sys_pt_regs *regs,
				   unsigned long cr2, int err);
extern void fill_in_regs(struct sys_pt_regs *regs, void *sc_ptr);
extern int copy_sc_to_user(void *to_ptr, void *from_ptr, void *data);
extern int copy_sc_from_user(void *to_ptr, void *from_ptr);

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
