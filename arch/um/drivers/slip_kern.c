#include "linux/stddef.h"
#include "linux/init.h"
#include "linux/netdevice.h"
#include "linux/if_arp.h"
#include "net_kern.h"
#include "net_user.h"
#include "kern.h"
#include "slip.h"

char *ptp_addr = "192.168.0.254";
struct net_device umn_dev;

struct net_device *slip_init(int private_size)
{
	void *private;

	private = kmalloc(private_size, GFP_KERNEL);
	if(private == NULL) return(NULL);
	umn_dev.priv = private;
	strncpy(umn_dev.name, "umn", IFNAMSIZ);
	umn_dev.init = NULL;
	umn_dev.hard_header_len = 0;
	umn_dev.addr_len = 4;
	umn_dev.type = ARPHRD_ETHER;
	umn_dev.tx_queue_len = 256;
	umn_dev.flags = IFF_NOARP;
	if(register_netdev(&umn_dev))
		printk("Couldn't initialize umn\n");
	
	return(&umn_dev);
}

static int umn_setup(char *str)
{
	if(*str++ != '='){
		printk("umn_setup : Expected '='\n");
		return(1);
	}
	ptp_addr = str;
	return(1);
}

__setup("umn", umn_setup);

static unsigned short slip_protocol(struct sk_buff *skbuff)
{
	return(htons(ETH_P_IP));
}

static int slip_set_mac(struct sockaddr *hwaddr, void *data)
{
	struct slip_data *pri = data;
	unsigned char *addr = (unsigned char *) hwaddr->sa_data;
	char in_addr[sizeof("255.255.255.255")];
	
	sprintf(in_addr, "%d.%d.%d.%d", addr[0], addr[1], addr[2], addr[3]);
	return(set_umn_addr(pri->slave, in_addr, ptp_addr));
}

struct net_kern_info umn_kern_info = {
	init:			slip_init,
	protocol:		slip_protocol,
	set_mac:		slip_set_mac,
	adjust_input_skb:	NULL,
	adjust_output_skb:	NULL,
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
