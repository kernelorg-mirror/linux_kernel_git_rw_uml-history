/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <sched.h>
#include <errno.h>
#include <termios.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include "stdio_console.h"
#include "user_util.h"
#include "kern_util.h"
#include "user.h"

void stdio_write(int fd, const char *string, int len)
{
	write(fd, string, len);
}

void stdio_rcv_proc(int fd)
{
	int n;
	char ch;

	while((n = read(fd, &ch, sizeof(ch))) == sizeof(ch)){
		stdio_receive_char(fd, ch);
	}
	if((n < 0) && (errno != EAGAIN))
		printk("stdio_rcv_proc read failed, errno = %d\n", errno);
}

struct termios cooked_tt;

void save_console_flags(void)
{
	tcgetattr(0, &cooked_tt);
}

void raw(int fd)
{
	struct termios tt;

	tcgetattr(fd, &tt);
	cfmakeraw(&tt);
	if(tcsetattr(fd, TCSADRAIN, &tt) < 0){
		printk("tcsetattr failed, errno = %d\n", errno);
		panic("raw() couldn't set fd raw");
	}
}

void cooked(int fd)
{
	if(tcsetattr(fd, TCSADRAIN, &cooked_tt) < 0){
		printk("tcsetattr failed, errno = %d\n", errno);
	}
}

struct xterm_info {
	char tty[2];
	int fd;
	int console_num;
	int *pid_out;
};

static void xterm_tramp(void *arg)
{
	struct xterm_info *info;
	int pid;
	char title[sizeof("Virtual Console nn\0")], flag[sizeof("Sxxnn\0")];

	info = arg;
	sprintf(flag, "-S%c%c%d", info->tty[0], info->tty[1], info->fd);
	sprintf(title, "Virtual Console %d", info->console_num);
	if((pid = fork()) != 0) *info->pid_out = pid;
	else {
		execlp("xterm", "xterm", flag, "-T", title, NULL);
		exit(1);
	}
}

int open_vt(int n, int *pid_out)
{
	struct xterm_info info;
	int master, slave;
	char dev[] = "/dev/ptyXX", c;

	if(n == 0) slave = 0;
	else {
		master = getmaster(dev);
		dev[strlen("/dev/")] = 't';
		slave = open(dev, O_RDWR);
		if(slave != -1){
			info.tty[0] = dev[strlen("/dev/pty")];
			info.tty[1] = dev[strlen("/dev/ptyX")];
			info.fd = master;
			info.console_num = n;
			info.pid_out = pid_out;
			input_cb(xterm_tramp, &info, sizeof(info));
			while((read(slave, &c, sizeof(c)) == sizeof(c)) && 
			      (c != '\n')) ;
		}
	}
	raw(slave);
	return(slave);
}

void update_console_size(int fd, unsigned short *rows_out, 
			 unsigned short *cols_out)
{
	struct winsize size;

	if(ioctl(fd, TIOCGWINSZ, &size) == 0){
		*rows_out = size.ws_row;
		*cols_out = size.ws_col;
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
