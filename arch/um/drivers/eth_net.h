#ifndef INCLUDE_NET_ETH_NET_H
#define INCLUDE_NET_ETH_NET_H

#define MAX_PACKET	1544
#define UML_NET_PORT	5299
#define DEFAULT_NET_NUM	100
#define UML_HDR_SIZE	(sizeof(unsigned int)*2)

enum packet_type {
	PACKET_DATA = 1,
	PACKET_MGMT
};
#endif
