#include <stdio.h>
#include <unistd.h>
#include <stddef.h>
#include <sched.h>
#include <sys/fcntl.h>
#include <sys/errno.h>
#include <sys/termios.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <sys/signal.h>
#include "user_util.h"
#include "kern_util.h"
#include "user.h"
#include "net_user.h"
#include "slip.h"

struct helper_arg {
	void *tramp_arg;
	int fd;
};

static int ifconfig_addr_tramp(void *arg)
{
	struct helper_arg *args = arg;
	char **argv = args->tramp_arg, error[256];

	execvp(argv[0], argv);
	sprintf(error, "exec of %s failed, errno = %d\n", argv[0], errno);
	write(args->fd, error, strlen(error));
	return(1);
}

static int run_ifconfig(char *prog, void *args, char *error_out, 
			int error_len)
{
	unsigned long stack;
	int pid, status, fds[2], n;
	struct helper_arg arg;

	stack = alloc_stack();
	pipe(fds);
	arg.tramp_arg = args;
	arg.fd = fds[1];
	pid = clone(ifconfig_addr_tramp, (void *) stack_sp(stack), SIGCHLD,
		    &arg);
	close(fds[1]);
	if(pid < 0){
		printk("clone of \"%s\" failed\n", prog);
		return(-1);
	}
	pid = waitpid(pid, &status, 0);
	n = read(fds[0], error_out, error_len - 1);
	error_out[n] = '\0';
	if(pid < 0){
		printk("wait for \"%s\" failed - errno = %d\n", prog, errno);
		return(-1);
	}
	if(!WIFEXITED(status) || (WEXITSTATUS(status) != 0)){
		close(fds[0]);
		return(-1);
	}
	close(fds[0]);
	free_stack(stack);
	return(0);
}

int slipify(int fd)
{
	int disc, sencap, n;

	disc = N_SLIP;
	sencap = 0;
	if((n = ioctl(fd, TIOCSETD, &disc)) < 0){
		printk("Failed to set slip line discipline - errno = %d\n",
		       errno);
		return(-1);
	}
	if(ioctl(fd, SIOCSIFENCAP, &sencap) < 0){
		printk("Couldn't set slip encapsulation - errno = %d\n",
		       errno);
		return(-1);
	}
	return(n);
}

int set_umn_addr(int fd, char *addr, char *ptp_addr)
{
	char slip_name[sizeof("slxxxx")], fd_name[sizeof("nnnnn")];
	char errors[3][256];
	char *helper_args[] = { "umn_helper", fd_name, ptp_addr, addr,
				NULL };
	char *ifconfig_args[] = { "um_ifconfig", slip_name, ptp_addr,
				  "pointopoint", addr, "up", NULL };
	int slipno;

	sprintf(fd_name, "%d", fd);

	/* Try running umn_helper first */
	if(!run_ifconfig(helper_args[0], helper_args, errors[0], 
			 sizeof(errors[0])))
		return(0);

	/* Then try setting up slip ourselves and then ifconfiging it
	 * with the old setuid ifconfig - this is for old 2.2 systems
	 * that don't have the current permissions checking in the slip
	 * driver.
	 */
	slipno = slipify(fd);
	sprintf(slip_name, "sl%d", slipno);
	if((slipno != -1) && 
	   !run_ifconfig(ifconfig_args[0], ifconfig_args, errors[1], 
			 sizeof(errors[1])))
		return(0);

	/* Now the only hope is that we're running as root and then we
	 * can run ifconfig directly
	 */
	if(getuid() == 0){
		ifconfig_args[0] = "ifconfig";
		if(!run_ifconfig(ifconfig_args[0], ifconfig_args, errors[2], 
				 sizeof(errors[2])))
			return(0);
	}
	else errors[2][0] = '\0';
	printk("umn - umn_helper failed : %s\n", errors[0]);
	printk("umn - um_ifconfig failed : %s\n", errors[1]);
	if(errors[2][0] != '\0'){
		printk("umn - ifconfig failed : %s\n", errors[2]);
	}
	return(1);
}

static int set_up_tty(int fd)
{
	int i;
	struct termios tios;

	if (tcgetattr(fd, &tios) < 0) {
		printk("could not get initial terminal attributes\n");
		return(-1);
	}

	tios.c_cflag = CS8 | CREAD | HUPCL | CLOCAL;
	tios.c_iflag = IGNBRK | IGNPAR;
	tios.c_oflag = 0;
	tios.c_lflag = 0;
	for (i = 0; i < NCCS; i++)
		tios.c_cc[i] = 0;
	tios.c_cc[VMIN] = 1;
	tios.c_cc[VTIME] = 0;

	cfsetospeed(&tios, B38400);
	cfsetispeed(&tios, B38400);

	if (tcsetattr(fd, TCSAFLUSH, &tios) < 0) {
		printk("failed to set terminal attributes\n");
		return(-1);
	}
	return(0);
}

static void slip_init(void *data)
{
	return;
}

static int slip_open(void *data)
{
	struct slip_data *pri = data;

	int sfd, mfd;

	if((mfd = get_pty()) < 0){
		printk("umn : Failed to open pty\n");
		return(-1);
	}
	if((sfd = open(ptsname(mfd), O_RDWR)) < 0){
		printk("Couldn't open tty for slip line\n");
		return(-1);
	}
	if(set_up_tty(sfd)) return(-1);
	pri->slave = sfd;
	return(mfd);	
}

static void slip_close(int fd, void *data)
{
	struct slip_data *pri = data;

	close(fd);
	close(pri->slave);	
}

/* SLIP protocol characters. */
#define END             0300		/* indicates end of frame	*/
#define ESC             0333		/* indicates byte stuffing	*/
#define ESC_END         0334		/* ESC ESC_END means END 'data'	*/
#define ESC_ESC         0335		/* ESC ESC_ESC means ESC 'data'	*/

static int slip_unesc(char *buf, int len)
{
	int i, count = 0, esc = 0;
	unsigned char s;

	for(i = 0; i < len; i++){
		s = buf[i];
	
		switch(s) {
		case END:
			if(count > 2) return(count);
			esc = 0;
			count = 0;
			continue;
		case ESC:
			esc = 1;
			continue;
		case ESC_ESC:
			if(esc){
				esc = 0;
				s = ESC;
			}
			break;
		case ESC_END:
			if(esc){
				esc = 0;
				s = END;
			}
			break;
		}
		buf[count++] = s;
	}
	panic("Incomplete packet");
	return(-1);
}

static int slip_read(int fd, void *buf, int len, void *data)
{
	struct slip_data *pri = data;
	int n;

	n = read(fd, pri->buf, len);
	if(n == 0) printk("umn_read hit EOF\n");
	else if(n < 0){
		if(errno == EIO) close(fd);
		return(-errno);
	}
	else {
		n = slip_unesc(pri->buf, sizeof(pri->buf));
		memcpy(buf, pri->buf, n);
	}
	return(n);
}

static int slip_esc(unsigned char *s, unsigned char *d, int len)
{
	unsigned char *ptr = d;
	unsigned char c;

	/*
	 * Send an initial END character to flush out any
	 * data that may have accumulated in the receiver
	 * due to line noise.
	 */

	*ptr++ = END;

	/*
	 * For each byte in the packet, send the appropriate
	 * character sequence, according to the SLIP protocol.
	 */

	while (len-- > 0) {
		switch(c = *s++) {
		case END:
			*ptr++ = ESC;
			*ptr++ = ESC_END;
			break;
		case ESC:
			*ptr++ = ESC;
			*ptr++ = ESC_ESC;
			break;
		default:
			*ptr++ = c;
			break;
		}
	}
	*ptr++ = END;
	return (ptr - d);
}

static int slip_write(int fd, void *buf, int len, void *data)
{
	struct slip_data *pri = data;
	int actual, n;

	actual = slip_esc(buf, pri->buf, len);
	while(((n = write(fd, pri->buf, actual)) < 0) && (errno == EINTR)) ;
	if(n < 0) return(-errno);
	else if(n == actual) return(len);
	else return(len - 1);
}



static int slip_set_mtu(int mtu, void *data)
{
	return(mtu);
}

struct net_user_info umn_user_info = {
	init:		slip_init,
	open:		slip_open,
	close:	 	slip_close,
	read:		slip_read,
	write: 		slip_write,
	set_mtu:	slip_set_mtu,
	max_packet:	BUF_SIZE
};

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
