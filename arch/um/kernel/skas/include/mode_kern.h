/* 
 * Copyright (C) 2002 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __SKAS_MODE_KERN_H__
#define __SKAS_MODE_KERN_H__

extern void flush_thread_skas(void);
extern void *_switch_to_skas(void *prev, void *next);
extern void start_thread_tt(struct pt_regs *regs, unsigned long eip, 
			    unsigned long esp);
extern int copy_thread_skas(int nr, unsigned long clone_flags, 
			    unsigned long sp, unsigned long stack_top, 
			    struct task_struct *p, struct pt_regs *regs);
extern void release_thread_skas(struct task_struct *task);
extern void exit_thread_skas(void);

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
