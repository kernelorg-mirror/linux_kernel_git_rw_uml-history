#ifndef __UM_UBD_USER_H
#define __UM_UBD_USER_H

struct io_thread_req {
	int read;
	int fd;
	unsigned long offset;
	unsigned long length;
	char *buffer;
};

extern int ubd_fs_size(int fd);
extern int open_ubd_fs(char *file, int *openflags);
extern int lseek_ubd_fs(int fd, int offset);
extern int read_ubd_fs(int fd, char *buffer, int len);
extern int write_ubd_fs(int fd, char *buffer, int len);
extern int start_io_thread(unsigned long sp, int *fds_out);
extern int do_io(struct io_thread_req *req);

#endif
