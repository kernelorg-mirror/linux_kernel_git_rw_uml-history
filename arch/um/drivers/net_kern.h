#ifndef __UM_NET_KERN_H
#define __UM_NET_KERN_H

#include "linux/netdevice.h"
#include "linux/skbuff.h"
#include "linux/socket.h"

struct uml_net_private {
	spinlock_t lock;
	struct timer_list tl;
	struct net_device_stats stats;
	int fd;
	unsigned short (*protocol)(struct sk_buff *);
	int (*set_mac)(struct sockaddr *hwaddr, void *);
	int (*open)(void *);
	void (*close)(int, void *);
	int (*read)(int, void *, int, void *);
	int (*write)(int, void *, int, void *);
	struct sk_buff *(*adjust_input_skb)(struct sk_buff *, int *);
	struct sk_buff *(*adjust_output_skb)(struct sk_buff *);
	int (*set_mtu)(int mtu, void *);
	int user[1];
};

struct net_kern_info {
	struct net_device *(*init)(int);
	unsigned short (*protocol)(struct sk_buff *);
	int (*set_mac)(struct sockaddr *hwaddr, void *);
	struct sk_buff *(*adjust_input_skb)(struct sk_buff *, int *);
	struct sk_buff *(*adjust_output_skb)(struct sk_buff *);
};

extern struct net_device *ether_init(int);
extern unsigned short ether_protocol(struct sk_buff *);
extern int ether_set_mac(struct sockaddr *hwaddr, void *);
#endif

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
