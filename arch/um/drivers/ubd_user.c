/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <unistd.h>
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/fcntl.h>
#include "user_util.h"
#include "user.h"
#include "ubd_user.h"

extern void panic(char *fmt, ...);

int open_ubd_fs(char *file, int *openflags)
{
	int fd;

	if((fd = open(file, *openflags, 0)) < 0){
		if((*openflags != O_RDWR) || 
		   ((errno != EROFS) && (errno != EACCES))) return(-errno);
		*openflags = O_RDONLY;
		if((fd = open(file, *openflags, 0)) < 0) return(-errno);
	}
	return(fd);
}

int read_ubd_fs(int fd, void *buffer, int len)
{
	return(read(fd, buffer, len));
}

int write_ubd_fs(int fd, char *buffer, int len)
{
	return(write(fd, buffer, len));
}

int ubd_is_dir(char *file)
{
	struct stat buf;

	if(stat(file, &buf) < 0) return(0);
	return(S_ISDIR(buf.st_mode));
}

int do_io(struct io_thread_req *req)
{
	int n;

	if(lseek(req->fd, req->offset, SEEK_SET) < 0){
		printk("do_io - lseek failed : errno = %d\n",
		       errno);
		return(-1);
	}
	if(req->read){
		n = read(req->fd, req->buffer, req->length);
		if(n != req->length) 
			memset(&req->buffer[n], 0, req->length - n);
		else if(n <= 0){
			printk("do_io - read returned %d : "
			       "errno = %d\n", n, errno);
			return(-1);
		}
	}
	else {
		n = write(req->fd, req->buffer, req->length);
		if(n != req->length){
			printk("do_io - write returned %d : "
			       "errno = %d\n", n, errno);
			return(-1);
		}
	}
	return(0);
}

int kernel_fds[2] = { -1, -1 };

int io_count = 0;

int io_thread(void *arg)
{
	struct io_thread_req req;
	int n;

	while(1){
		n = read(kernel_fds[0], &req, sizeof(req));
		if(n < 0) printk("io_thread - read returned %d, errno = %d\n",
				 n, errno);
		else if(n < sizeof(req)){
			printk("io_thread - short read : length = %d\n", n);
			continue;
		}
		io_count++;
		do_io(&req);
		if(write(kernel_fds[1], &req, sizeof(req)) != sizeof(req))
			printk("io_thread - write failed, errno = %d\n",
			       errno);
	}
}

int start_io_thread(unsigned long sp, int *fds_out)
{
	int pid;

	if((kernel_fds[0] = get_pty()) < 0) return(-1);
	raw(kernel_fds[0], 1);
	if((fds_out[0] = open(ptsname(kernel_fds[0]), O_RDWR)) < 0){
		printk("Couldn't open tty for slip line\n");
		return(-1);
	}
	fds_out[1] = fds_out[0];
	kernel_fds[1] = kernel_fds[0];
	pid = clone(io_thread, (void *) sp, CLONE_VM | CLONE_FILES | SIGCHLD,
		    NULL);
	if(pid < 0){
		printk("start_io_thread - clone failed : errno = %d\n", errno);
		return(-1);
	}
	register_pid(pid);
	return(0);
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
