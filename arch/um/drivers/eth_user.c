#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include <sched.h>
#include <signal.h>
#include <errno.h>

#include "user_util.h"
#include "eth_net.h"

int uml_net_user_join(int fd, int net_num)
{
	unsigned int header[3];
	int retval = 0;

	if (fd < 0)
		return -ENOTCONN;

	header[0] = htonl(PACKET_MGMT);
	header[1] = htonl(sizeof(unsigned int));
	header[2] = htonl(net_num);

try_again1:
	retval = write(fd, header, UML_HDR_SIZE + sizeof(unsigned int));
	if (retval < 0) {
		if (errno == EAGAIN || errno == EINTR) {
			goto try_again1;
		}
	}
	return 0;
}

int uml_net_user_open(struct sockaddr *addr, void *dev, int irq)
{
	struct sockaddr_in *sin = (struct sockaddr_in *)addr;
	int new_fd;
	int ret;

	if ((new_fd = socket(PF_INET, SOCK_STREAM, 0)) < 0)
		return -ENOMEM;

	if (connect(new_fd,(struct sockaddr*)sin,
		    sizeof(struct sockaddr)) < 0) {
		close(new_fd);
		return -ENOTCONN;
	}

	ret = activate_fd(irq, new_fd, dev);

	return new_fd;
}

int uml_net_user_tx(int fd, char *buffer, int len)
{
        unsigned char hbuf[MAX_PACKET + UML_HDR_SIZE];
        unsigned char *buf = hbuf + UML_HDR_SIZE;
	unsigned int *header = (unsigned int*)hbuf;
	// unsigned int header[2];
	int retval = 0;

        if (fd < 0)
		return -ENOTCONN;

        memcpy(buf,buffer,len);

	header[0] = htonl(PACKET_DATA);
	header[1] = htonl(len);

try_again2:
	retval = write(fd, hbuf, UML_HDR_SIZE + len);
	if (retval < 0) {
		if (errno == EINTR) {
			goto try_again2;
		}
	} else {
          retval -= UML_HDR_SIZE;
        }
	return retval;
}

int uml_net_user_rx(int fd, char *buf, int len)
{
	int retval = 0;
	int header[2];

        if (fd < 0)
		return 0;

try_again3:
	retval = read(fd, header, UML_HDR_SIZE);
	if (retval <= 0) {
		if (errno == EINTR) {
			goto try_again3;
		}
		return retval;
	} else {
try_again4:
		retval = read(fd, buf, ntohl(header[1]));
		if (retval <= 0) {
			if (errno == EAGAIN || errno == EINTR) {
				goto try_again4;
			}
			return retval;
		}
	}

	reactivate_fd(fd);
	return retval;
}

int __inline__ uml_net_user_close(int fd)
{
	close(fd);
	return 0;
}
