#ifndef __UM_NET_USER_H__
#define __UM_NET_USER_H__

struct net_user_info {
	void (*init)(void *, void *);
	int (*open)(void *);
	void (*close)(int, void *);
	int (*write)(int, void *, int, void *);
	int (*read)(int, void *, int, void *);
	int (*set_mtu)(int mtu, void *);
	int max_packet;
};

void ether_user_init(void *data, void *dev);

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
