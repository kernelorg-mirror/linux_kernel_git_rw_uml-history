/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include "ssl.h"
#include "chan.h"
#include "user.h"
#include "user_util.h"
#include "kern_util.h"

int tty_read(struct io_chan *chan, void *tty)
{
	int n, count = 0;
	char ch;

	while((n = read(chan->in_fd, &ch, sizeof(ch))) == sizeof(ch)){
		tty_receive_char(tty, ch);
		count++;
	}
	if(n < 0){
		if(errno == EIO){
			tty_eof(tty, &chan->hung_up);
			return(0);
		}  
		else if(errno != EAGAIN){
			 printk("tty_read read failed, errno = %d\n", errno);
			 return(-1);
		}
	}
	return(1);
}

int open_fd(struct io_chan *chan)
{
	int err;

	if((err = raw(chan->in_fd, 1))) return(err);
	if((err = raw(chan->out_fd, 1))) return(err);
	return(0);
}

struct xterm_info {
	char tty[2];
	int fd;
	int console_num;
	int *pid_out;
	char *title;
};

static void xterm_tramp(void *arg)
{
	struct xterm_info *info;
	int pid;
	char title[256], flag[sizeof("Sxxnn\0")];

	info = arg;
	sprintf(flag, "-S%c%c%d", info->tty[0], info->tty[1], info->fd);
	sprintf(title, info->title, info->console_num);
	if((pid = fork()) != 0) *info->pid_out = pid;
	else {
		execlp("xterm", "xterm", flag, "-T", title, NULL);
		printk("execlp of xterm failed - errno = %d\n");
		exit(1);
	}
}

int open_xterm(struct io_chan *chan)
{
	struct xterm_info info;
	int master, slave;
	char dev[] = "/dev/ptyXX", c;

	master = getmaster(dev, 1);
	if(master == -1) return(-ENODEV);
	dev[strlen("/dev/")] = 't';
	slave = open(dev, O_RDWR);
	if(slave == -1) return(-errno);
	info.tty[0] = dev[strlen("/dev/pty")];
	info.tty[1] = dev[strlen("/dev/ptyX")];
	info.fd = master;
	info.console_num = chan->data.xterm.line;
	info.pid_out = &chan->data.xterm.pid;
	info.title = chan->data.xterm.title;
	tracing_cb(xterm_tramp, &info);
	while((read(slave, &c, sizeof(c)) == sizeof(c)) && 
	      (c != '\n')) ;
	raw(slave, 1);
	chan->in_fd = slave;
	chan->out_fd = slave;
	register_pid(chan->data.xterm.pid);
	return(0);
}

int open_pty(struct io_chan *chan)
{
	char dev[sizeof("/dev/ptyxx\0")] = "/dev/ptyxx";

	chan->in_fd = getmaster(dev, 1);
	if(chan->in_fd < 0) return(-errno);
	chan->out_fd = chan->in_fd;
	if(chan->data.pty.announce) 
		(*chan->data.pty.announce)(dev, chan->data.pty.dev);
	return(0);
}

int open_tty(struct io_chan *chan)
{
	int fd;

	fd = open(chan->data.tty, O_RDWR);
	if(fd < 0) return(-errno);
	chan->in_fd = fd;
	chan->out_fd = fd;
	raw(fd, 1);
	return(0);
}

int open_socket(struct io_chan *chan)
{
	struct sockaddr_in addr;
	int sock;

	sock = socket(PF_INET, SOCK_STREAM, 0);
	if(sock < 0) return(-errno);
	addr.sin_family = AF_INET;
	addr.sin_port = htons(chan->data.sock.port);
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	if(bind(sock, &addr, sizeof(addr)) < 0)	return(-errno);
	if(listen(sock, 1) < 0)	return(-errno);
	chan->data.sock.listen_sock = -1;
	chan->data.sock.connected = 0;
	chan->in_fd = sock;
	chan->out_fd = sock;	
	return(0);
}

void accept_connection(struct io_chan *chan)
{
	int fd, err;

	if((fd = accept(chan->in_fd, NULL, 0)) < 0){
		printk("tty_read: accept failed - errno = %d\n", 
		       errno);
	}
	chan->data.sock.listen_sock = chan->in_fd;
	chan->data.sock.connected = 1;
	chan->in_fd = fd;
	chan->out_fd = fd;
	if(chan->data.sock.irq_setup){
		void *data = chan->data.sock.irq_data;
		err = (*chan->data.sock.irq_setup)(chan->in_fd, data);
		if(err){
			printk("accept_interrupt : setting up socket irq "
			       "failed : errno = %d\n", -err);	
		}
	}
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
