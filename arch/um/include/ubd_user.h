/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#ifndef __UM_UBD_USER_H
#define __UM_UBD_USER_H

struct io_thread_req {
	int read;
	int fd;
	unsigned long offset;
	unsigned long length;
	char *buffer;
	void *req;
};

extern int ubd_fs_size(int fd);
extern int open_ubd_fs(char *file, int *openflags);
extern int lseek_ubd_fs(int fd, int offset);
extern int read_ubd_fs(int fd, void *buffer, int len);
extern int write_ubd_fs(int fd, char *buffer, int len);
extern int start_io_thread(unsigned long sp, int *fds_out);
extern int do_io(struct io_thread_req *req);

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
