#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include <time.h>
#include <sched.h>
#include <signal.h>
#include <errno.h>

#include "user.h"
#include "user_util.h"
#include "eth_net.h"

int uml_net_user_mac(void)
{
	static int first = 1;

	if(first) {
		srand(time(NULL));
		first = 0;
	}
	return rand();
}

static int nb_write(int fd, void *buf, int tot) {
	int len = 0;
	int remain = tot;
	int retval;

write_try_again:
	retval = write(fd, buf+len, remain);
	if (retval < 0) {
		if (errno == EAGAIN || errno == EINTR) {
			goto write_try_again;
		}
		return -1;
	}
	if (retval < remain) {
		remain -= retval;
		len += retval;
		goto write_try_again;
	}
	return 0;
}

static int nb_read(int fd, void *buf, int tot, int flag) {
	int len = 0;
	int remain = tot;
	int retval;

read_try_again:
	retval = read(fd, buf+len, remain);
	if (retval < 0) {
		if (errno == EINTR) {
			goto read_try_again;
		}
		if (flag && (errno == EAGAIN)) {
			goto read_try_again;
		} else {
			return 0;
		}
		return -1;
	}
	if(retval < remain) {
		if(!retval) {
			return -1;
		}
		len += retval;
		remain -= retval;
		flag = 1;
		goto read_try_again;
	}
	return tot;
}

int uml_net_user_join(int fd, int net_num)
{
	unsigned int header[3];

	if (fd < 0)
		return -ENOTCONN;

	header[0] = htonl(PACKET_MGMT);
	header[1] = htonl(sizeof(unsigned int));
	header[2] = htonl(net_num);

	return nb_write(fd, header, UML_HDR_SIZE + sizeof(unsigned int));
}

int uml_net_user_open(struct sockaddr *addr, void *dev, int irq,int net_num)
{
	int new_fd;

	if ((new_fd = socket(addr->sa_family, SOCK_STREAM, 0)) < 0)
		return -ENOMEM;

	if (connect(new_fd,(struct sockaddr*)addr,
		    sizeof(struct sockaddr)) < 0) {
		close(new_fd);
		return -ENOTCONN;
	}

        if(uml_net_user_join(new_fd,net_num) < 0) {
		close(new_fd);
		return -ENOTCONN;
	}

	return new_fd;
}

int uml_net_user_tx(int fd, char *buffer, int len)
{
        unsigned char hbuf[MAX_PACKET + UML_HDR_SIZE];
        unsigned char *buf = hbuf + UML_HDR_SIZE;
	unsigned int *header = (unsigned int*)hbuf;
	int retval = 0;

        if (fd < 0)
		return -ENOTCONN;

	if(len > MAX_PACKET) panic("Too big packet");

        memcpy(buf,buffer,len);

	header[0] = htonl(PACKET_DATA);
	header[1] = htonl(len);

	retval = nb_write(fd, hbuf, UML_HDR_SIZE + len);
	if (retval) {
		return -1;
        }
	return len;
}

int uml_net_user_rx(int fd, char *buf, int len)
{
	int retval = 0;
	int header[2];

        if (fd < 0)
		return -1;

	retval = nb_read(fd, header, UML_HDR_SIZE,0);
	if (retval < 0) {
		return -1;
	}
	if(retval) {
		retval = nb_read(fd, buf, ntohl(header[1]),1);
		if (retval < 0) {
			return -1;
		}
	}

	reactivate_fd(fd);
	return retval;
}

int __inline__ uml_net_user_close(int fd)
{
	shutdown(fd,SHUT_RDWR);
	return 0;
}
