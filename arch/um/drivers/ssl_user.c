/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <termios.h>
#include "ssl.h"
#include "user_util.h"
#include "user.h"

static int fd_count = 0;
static int maxfd = -1;
static fd_set read_fds;

void ssl_add_fd(int fd)
{
	if(fd_count == 0)
		FD_ZERO(&read_fds);
	FD_SET(fd, &read_fds);
	fd_count++;
	if(fd >= maxfd)
		maxfd = fd + 1;
}

static int ssl_rcv_proc(void *unused)
{
	fd_set r;
	int i, n;
	char ch, dev[sizeof("/dev/ptyxx\0")] = "/dev/ptyxx";

	set_cmdline("(serial line receive thread)");
	while(1){
		while(fd_count == 0) sleep(1);
		while(fd_count != 0){
			memcpy(&r, &read_fds, sizeof(r));
			n = select(maxfd, &r, NULL, NULL, NULL);
			if(n < 0){
				printk("ssl_rcv_proc : select failed, errno = %d\n", errno);
				PROC_UNTESTED();
				continue;
			}
			for(i=0;i<maxfd;i++){
				if(FD_ISSET(i, &r)){
					n = read(i, &ch, sizeof(ch));
					if(n != 1){
						close(i);
						n = getmaster(dev);
						printk("ssl : Line closed, reopened on %s\n", dev);
						if(dup2(n, i) < 0) panic("ssl couldn't dup");
						continue;
					}
					ssl_receive_char(i, ch);
				}
			}
		}
	}
}

int ssl_thread(unsigned long sp)
{
	int pid;

	pid = clone(ssl_rcv_proc, (void *) sp, 
		    CLONE_VM | CLONE_FILES | CLONE_SIGHAND | SIGCHLD, NULL);
	register_pid(pid, 0);
	return(pid);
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
