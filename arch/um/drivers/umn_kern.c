/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include "linux/init.h"
#include "linux/netdevice.h"
#include "linux/skbuff.h"
#include "linux/if_arp.h"
#include "linux/init.h"
#include <linux/spinlock.h>
#include "umn.h"
#include "user_util.h"
#include "kern.h"
#include "kern_util.h"

struct umn {
	int used;
	int tty_fd;
	int slave;
	int orig_disc;
	int slipno;
	int rcount;
	int esc;
	char rbuff[3000];
	int buffsize;
	struct net_device dev;
	char *ptp_addr;
	spinlock_t lock;
};

struct umn umn = { 0, -1, -1, -1, -1, -1, 0, { }, 0, { }, "192.168.0.254",
                   SPIN_LOCK_UNLOCKED };

static int xmit(struct sk_buff *skb, struct net_device *dev)
{
	unsigned long flags;
	int ret;

	spin_lock_irqsave(&umn.lock, flags);
	ret = umn_send_packet(umn.tty_fd, skb->data, skb->len);
	dev_kfree_skb(skb);
	spin_unlock_irqrestore(&umn.lock, flags);
	return(ret);
}

void umn_rcv(char *data, int len)
{
	struct sk_buff *skb;

	skb = dev_alloc_skb(len);
	memcpy(skb_put(skb, len), data, len);
	skb->mac.raw = skb->data;
	skb->dev = &umn.dev;
	skb->protocol = htons(ETH_P_IP);
	netif_rx(skb);
}

/* SLIP protocol characters. */
#define END             0300		/* indicates end of frame	*/
#define ESC             0333		/* indicates byte stuffing	*/
#define ESC_END         0334		/* ESC ESC_END means END 'data'	*/
#define ESC_ESC         0335		/* ESC ESC_ESC means ESC 'data'	*/

void slip_unesc(unsigned char s)
{

	switch(s) {
	case END:
		if (umn.rcount > 2)  {
	                umn_rcv(umn.rbuff, umn.rcount);
		}
	        umn.esc = 0;
		umn.rcount = 0;
		return;

	case ESC:
	        umn.esc = 1;
		return;
	case ESC_ESC:
  	        if(umn.esc){
		        umn.esc = 0;
			s = ESC;
		}
		break;
	case ESC_END:
  	        if(umn.esc){
		        umn.esc = 0;
			s = END;
		}
		break;
	}
        if (umn.rcount < umn.buffsize)  {
	        umn.rbuff[umn.rcount++] = s;
		return;
	}
	printk("umn receive overflow\n");
}

spinlock_t umn_lock = SPIN_LOCK_UNLOCKED;

void umn_handler(int irq, void *dev, struct pt_regs *unused)
{
	umn_read(umn.tty_fd);
	reactivate_fd(umn.tty_fd);	
}

static int umn_open(struct net_device *dev)
{
	int err;

	spin_lock(&umn_lock);
	if(umn.used){
		spin_unlock(&umn_lock);
		return(-ENXIO);
	}
	umn.used = 1;
	spin_unlock(&umn_lock);
	umn.tty_fd = open_umn_tty(&umn.orig_disc, &umn.slave, &umn.slipno);
	umn.rcount = 0;
	umn.esc = 0;
	umn.buffsize = sizeof(umn.rbuff)/sizeof(umn.rbuff[0]);
	if((err = um_request_irq(UMN_IRQ, umn.tty_fd, umn_handler, 
				 SA_INTERRUPT, "umn", &umn)) != 0)
		printk("umn_init : request_irq failed - errno = %d\n", -err);
	if(umn.tty_fd == -1) return(-1);
	else return(0);
}

static int umn_close (struct net_device *dev)
{
	spin_lock(&umn_lock);
	if(!umn.used){
		spin_unlock(&umn_lock);
		return(-ENXIO);
	}
	umn.used = 0;
	spin_unlock(&umn_lock);
	close_umn_tty(umn.tty_fd, umn.slave, umn.orig_disc);
	free_irq(UMN_IRQ, &umn);
	return(0);
}

static int umn_ioctl (struct net_device *dev, struct ifreq *ifr, int cmd)
{
	printk("umn ioctl = %d\n", cmd);
	if((cmd >= SIOCDEVPRIVATE) && (cmd <= SIOCDEVPRIVATE + 15))
		return(-EOPNOTSUPP);
	KERN_UNTESTED();
	return(-EOPNOTSUPP);
}

static int set_addr(struct net_device *dev, void *addr)
{
	struct sockaddr *sa;
	char in_addr[sizeof("255.255.255.255")];
	unsigned char *eth_addr;

	sa = addr;
	eth_addr = (unsigned char *) sa->sa_data;
	sprintf(in_addr, "%d.%d.%d.%d", eth_addr[0], eth_addr[1], eth_addr[2], 
		eth_addr[3]);
	return(set_umn_addr(umn.slipno, in_addr, umn.ptp_addr));
}

static int init_dev(struct net_device *dev)
{
	dev->mtu = 1500;
	dev->hard_start_xmit = xmit;
	dev->open = umn_open;
	dev->stop = umn_close;
	dev->get_stats = NULL;
	dev->do_ioctl = umn_ioctl;
	dev->hard_header_len = 0;
	dev->addr_len	= 4;
	dev->type = ARPHRD_ETHER;
	dev->tx_queue_len = 256;
	dev->set_mac_address = set_addr;
	dev_init_buffers(dev);
	dev->flags = IFF_NOARP;
	return 0;
}

int __init umn_init(void)
{
	struct net_device *d;

	d = &umn.dev;
	strncpy(d->name, "umn", IFNAMSIZ);
	d->init = init_dev;
	if(register_netdev(d))
		printk("Couldn't initialize umn\n");
	return(0);
}

__initcall(umn_init);

static int umn_setup(char *str)
{
	if(*str++ != '='){
		printk("umn_setup : Expected '='\n");
		return(1);
	}
	umn.ptp_addr = str;
	return(1);
}

__setup("umn", umn_setup);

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
