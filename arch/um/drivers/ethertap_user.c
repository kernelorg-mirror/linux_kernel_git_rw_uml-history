#include <stdio.h>
#include <unistd.h>
#include <stddef.h>
#include <fcntl.h>
#include <sys/errno.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/un.h>
#include "user.h"
#include "kern_util.h"
#include "net_user.h"
#include "etap.h"

#define MAX_PACKET 1500

void etap_user_init(void *data, void *dev)
{
	struct ethertap_data *pri = data;

	pri->dev = dev;
}

struct etap_open_data {
	char *name;
	char *gate;
	char *addr;
	int fd;
	int me;
	int err;
};

void etap_tramp(void *arg)
{
	struct etap_open_data *data = arg;
	int pid, status, n;
	char fd_buf[sizeof("nnnnnn\0")], addr_buf[sizeof("nnn.nnn.nnn.nnn\0")];
	char gate_buf[sizeof("nnn.nnn.nnn.nnn\0")], c;
	char *args[] = { "ethertap_helper", data->name, fd_buf, 
			 gate_buf, addr_buf, NULL };

	sprintf(fd_buf, "%d", data->fd);
	strcpy(addr_buf, data->gate);
	strcpy(gate_buf, data->addr);
	data->err = 0;
	if((pid = fork()) == 0){
		close(data->me);
		execvp(args[0], args);
		exit(errno);
	}
	else if(pid < 0) data->err = errno;
	n = read(data->me, &c, sizeof(c));
	if(n != sizeof(c)){
		printk("etap_open - failed to read response from helper : "
		       "return = %d, errno = %d\n", n, errno);
		if(waitpid(pid, &status, 0) < 0) data->err = errno;
		else if(!WIFEXITED(status) || (WEXITSTATUS(status) != 1)){
			printk("'ethertap_helper' didn't exit with "
			       "status 1\n");
			data->err = EINVAL;
		}
		else data->err = EINVAL;
	}
	else if(c != 1) data->err = EINVAL;
}

static int etap_open(void *data)
{
	struct ethertap_data *pri = data;
	struct etap_open_data tap_data;
	int fds[2];

	tap_data.name = pri->dev_name;
	if(socketpair(PF_UNIX, SOCK_DGRAM, 0, fds) < 0){
		printk("socketpair failed - errno = %d\n", errno);
		return(-errno);
	}
	tap_data.fd = fds[1];
	tap_data.me = fds[0];
	tap_data.gate = pri->gate_addr;
	tap_data.addr = pri->addr;
	tracing_cb(etap_tramp, &tap_data);
	if(tap_data.err != 0){
		printk("etap_tramp failed - errno = %d\n", tap_data.err);
		return(-tap_data.err);
	}
	pri->helper_fd = fds[1];
	return(fds[0]);
}

static void etap_close(int fd, void *data)
{
	struct ethertap_data *pri = data;

	shutdown(pri->helper_fd, SHUT_RDWR);
}

static int etap_read(int fd, void *buf, int len, void *data)
{
	int n;

	while(((n = read(fd, buf, len)) < 0) && 
	      ((errno == EINTR) || (errno == EAGAIN))) ;
	if(n < 0) return(-errno);
	return(n);
}

static int etap_write(int fd, void *buf, int len, void *data)
{
	int n;

	while(((n = write(fd, buf, len)) < 0) && 
	      ((errno == EINTR) || (errno == EAGAIN))) ;
	if(n < 0) return(-errno);
	return(n);
}

static int etap_set_mtu(int mtu, void *data)
{
	return(mtu);
}

struct net_user_info ethertap_user_info = {
	init:		etap_user_init,
	open:		etap_open,
	close:	 	etap_close,
	read:		etap_read,
	write: 		etap_write,
	set_mtu:	etap_set_mtu,
	max_packet:	MAX_PACKET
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
