/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __STDIO_CONSOLE_H
#define __STDIO_CONSOLE_H

extern int stdio_console_thread(unsigned long sp);
extern void stdio_receive_char(int fd, char ch);
extern int stdio_start_thread(int pid);
extern void stdio_rcv_proc(int fd);
extern int open_vt(int n, int *pid_out);
extern void stdio_write(int fd, const char *string, int len);
extern void update_console_size(int fd, unsigned short *rows_out, 
				unsigned short *cols_out);
extern void raw(int fd);
extern void cooked(int fd);
extern void save_console_flags(void);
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
