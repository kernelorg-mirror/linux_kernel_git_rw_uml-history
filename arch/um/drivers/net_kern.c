/*
 * Copyright (C) 2001 Lennert Buytenhek (buytenh@gnu.org) and 
 * James Leu (jleu@mindspring.net).
 * Copyright (C) 2001 by various other people who didn't put their name here.
 * Licensed under the GPL.
 */

#include "linux/config.h"
#include "linux/kernel.h"
#include "linux/netdevice.h"
#include "linux/skbuff.h"
#include "linux/socket.h"
#include "linux/spinlock.h"
#include "linux/module.h"
#include "linux/init.h"
#include "linux/etherdevice.h"
#include "linux/list.h"
#include "linux/inetdevice.h"
#include "user_util.h"
#include "net_kern.h"
#include "net_user.h"
#include "slip.h"
#include "etap.h"
#include "daemon.h"
#include "mcast.h"

LIST_HEAD(opened);

struct uml_net devices[MAX_UML_NETDEV] = {
	[ 0 ... MAX_UML_NETDEV - 1 ] = 
	{
		user:		NULL,
		kern:		NULL,
		private_size:	0,
	}
};

static int eth_setup(char *str)
{
	char *end;
	int n;

	n = simple_strtoul(str, &end, 0);
	if(end == str){
		printk(KERN_ERR "eth_setup: Failed to parse '%s'\n", str);
		return(1);
	}
	if((n < 0) || (n > sizeof(devices)/sizeof(devices[0]))){
		printk(KERN_ERR "eth_setup: device %d out of range\n", n);
		return(1);
	}
	str = end;
	if(*str != '='){
		printk(KERN_ERR 
		       "eth_setup: expected '=' after device number\n");
		return(1);
	}
	str++;
#ifdef CONFIG_UML_NET_ETHERTAP
	if(!strncmp(str, "ethertap", strlen("ethertap"))){
		ethertap_setup(&str[strlen("ethertap")], &devices[n]);
		return(1);
	}
#endif
#ifdef CONFIG_UML_NET_DAEMON
	if(!strncmp(str, "daemon", strlen("daemon"))){
		daemon_setup(&str[strlen("daemon")], &devices[n]);
		return(1);
	}
#endif
#ifdef CONFIG_UML_NET_SLIP
	if(!strncmp(str, "slip", strlen("slip"))){
		slip_setup(&str[strlen("slip")], &devices[n]);
		return(1);
	}
#endif
#ifdef CONFIG_UML_NET_MCAST
	if(!strncmp(str, "mcast", strlen("mcast"))){
		mcast_setup(&str[strlen("mcast")], &devices[n]);
		return(1);
	}
#endif
	printk(KERN_ERR "Unknown transport in eth_setup : %s\n", str);
	return(1);
}

__setup("eth", eth_setup);

int ndev = 0;

static int uml_net_rx(struct net_device *dev)
{
	struct uml_net_private *lp = dev->priv;
	int pkt_len;
	struct sk_buff *skb;

	/* If we can't allocate memory, try again next round. */
	if ((skb = dev_alloc_skb(dev->mtu)) == NULL) {
		lp->stats.rx_dropped++;
		return 0;
	}

	skb->dev = dev;
	skb_put(skb, dev->mtu);
	skb->mac.raw = skb->data;
	pkt_len = (*lp->read)(lp->fd, &skb, lp);

	reactivate_fd(lp->fd);
	if (pkt_len > 0) {
		skb_trim(skb, pkt_len);
		skb->protocol = (*lp->protocol)(skb);
		netif_rx(skb);

		lp->stats.rx_bytes += skb->len;
		lp->stats.rx_packets++;
		return pkt_len;
	}

	kfree_skb(skb);
	return pkt_len;
}

void uml_net_interrupt(int irq, void *dev_id, struct pt_regs *regs)
{
	struct net_device *dev = dev_id;
	struct uml_net_private *lp = dev->priv;
	int err;

	if (netif_running(dev)) {
		spin_lock(&lp->lock);
		while((err = uml_net_rx(dev)) > 0) ;
		if(err < 0) {
			printk(KERN_ERR 
			       "Device '%s' read returned %d, shutting it "
			       "down\n", dev->name, err);
			dev->flags &= ~IFF_UP;
			dev_close(dev);
		}
		spin_unlock(&lp->lock);
	}
}

static int uml_net_open(struct net_device *dev)
{
	struct uml_net_private *lp = dev->priv;
	int err;

	spin_lock(&lp->lock);

	if(lp->fd >= 0){
		err = -ENXIO;
		goto out;
	}

	lp->fd = (*lp->open)(&lp->user);
	if(lp->fd < 0){
		err = lp->fd;
		goto out;
	}

	err = um_request_irq(dev->irq, lp->fd, uml_net_interrupt,
			     SA_INTERRUPT | SA_SHIRQ, dev->name, dev);
	if(err != 0){
		printk(KERN_ERR "uml_net_open: failed to get irq(%d)\n", err);
		(*lp->close)(lp->fd, &lp->user);
		lp->fd = -1;
		err = -ENETUNREACH;
	}

	lp->tl.data = (unsigned long) &lp->user;
	netif_start_queue(dev);

	list_add(&lp->list, &opened);
	MOD_INC_USE_COUNT;
 out:
	spin_unlock(&lp->lock);
	return(err);
}

static int uml_net_close(struct net_device *dev)
{
	struct uml_net_private *lp = dev->priv;
	
	netif_stop_queue(dev);
	spin_lock(&lp->lock);

	free_irq(dev->irq, dev);
	(*lp->close)(lp->fd, &lp->user);
	lp->fd = -1;
	list_del(&lp->list);
	
	MOD_DEC_USE_COUNT;
	spin_unlock(&lp->lock);
	return 0;
}

static int uml_net_start_xmit(struct sk_buff *skb, struct net_device *dev)
{
	struct uml_net_private *lp = dev->priv;
	unsigned long flags;
	int len;

	netif_stop_queue(dev);

	spin_lock_irqsave(&lp->lock, flags);

	len = (*lp->write)(lp->fd, skb, lp);

	if(len == skb->len) {
		lp->stats.tx_packets++;
		lp->stats.tx_bytes += skb->len;
		dev->trans_start = jiffies;
		netif_start_queue(dev);

		/* this is normally done in the interrupt when tx finishes */
		netif_wake_queue(dev);
	} 
	else if(len == 0){
		netif_start_queue(dev);
		lp->stats.tx_dropped++;
	}
	else {
		netif_start_queue(dev);
		printk(KERN_ERR "uml_net_start_xmit: failed(%d)\n", len);
	}

	spin_unlock_irqrestore(&lp->lock, flags);

	dev_kfree_skb(skb);

	return 0;
}

static struct net_device_stats *uml_net_get_stats(struct net_device *dev)
{
	struct uml_net_private *lp = dev->priv;
	return &lp->stats;
}

static void uml_net_set_multicast_list(struct net_device *dev)
{
	if (dev->flags & IFF_PROMISC) return;
	else if (dev->mc_count)	dev->flags |= IFF_ALLMULTI;
	else dev->flags &= ~IFF_ALLMULTI;
}

static void uml_net_tx_timeout(struct net_device *dev)
{
	dev->trans_start = jiffies;
	netif_wake_queue(dev);
}

static int uml_net_set_mac(struct net_device *dev, void *addr)
{
	struct uml_net_private *lp = dev->priv;
	struct sockaddr *hwaddr = addr;
	int err;

	spin_lock(&lp->lock);

	err = (*lp->set_mac)(hwaddr, &lp->user);

	spin_unlock(&lp->lock);

	return err;
}

static int uml_net_change_mtu(struct net_device *dev, int new_mtu)
{
	struct uml_net_private *lp = dev->priv;
	int err = 0;

	spin_lock(&lp->lock);

	new_mtu = (*lp->set_mtu)(new_mtu, &lp->user);
	if(new_mtu < 0){
		err = new_mtu;
		goto out;
	}

	dev->mtu = new_mtu;

 out:
	spin_unlock(&lp->lock);
	return err;
}

static int uml_net_ioctl(struct net_device *dev, struct ifreq *ifr, int cmd)
{
	return(-EINVAL);
}

void uml_net_user_timer_expire(unsigned long _conn)
{
#ifdef undef
	struct connection *conn = (struct connection *)_conn;

	dprintk(KERN_INFO "uml_net_user_timer_expire [%p]\n", conn);
	do_connect(conn);
#endif
}

int __init uml_net_probe(void)
{
	struct net_device *dev;
	struct uml_net_private *lp;
	int i;

	for(i = 0; i < sizeof(devices)/sizeof(devices[0]); i++){
		if(devices[i].user == NULL) continue;
		devices[i].private_size += sizeof(struct uml_net_private) + 
			sizeof(((struct uml_net_private *) 0)->user);
		printk(KERN_INFO "Netdevice %d : ", i);
		dev = (*devices[i].kern->init)(devices[i].private_size,
					       devices[i].transport_index);

		if (dev == NULL)
			return -ENOMEM;

		dev->mtu = devices[i].user->max_packet;
		dev->open = uml_net_open;
		dev->hard_start_xmit = uml_net_start_xmit;
		dev->stop = uml_net_close;
		dev->get_stats = uml_net_get_stats;
		dev->set_multicast_list = uml_net_set_multicast_list;
		dev->tx_timeout = uml_net_tx_timeout;
		dev->set_mac_address = uml_net_set_mac;
		dev->change_mtu = uml_net_change_mtu;
		dev->do_ioctl = uml_net_ioctl;
		dev->watchdog_timeo = (HZ >> 1);
		dev->irq = UM_ETH_IRQ;

		lp = dev->priv;
		spin_lock_init(&lp->lock);
		init_timer(&lp->tl);
		lp->tl.function = uml_net_user_timer_expire;
		lp->list = ((struct list_head) LIST_HEAD_INIT(lp->list));
		memset(&lp->stats, 0, sizeof(lp->stats));
		lp->fd = -1;
		lp->protocol = devices[i].kern->protocol;
		lp->set_mac = devices[i].kern->set_mac;
		lp->open = devices[i].user->open;
		lp->close = devices[i].user->close;
		lp->read = devices[i].kern->read;
		lp->write = devices[i].kern->write;
		lp->set_mtu = devices[i].user->set_mtu;
		
		if(devices[i].user->init) 
			(*devices[i].user->init)(&lp->user, dev);
	}
	return(0);
}

static void close_devices(void)
{
	struct list_head *ele;
	struct uml_net_private *lp;	

	list_for_each(ele, &opened){
		lp = list_entry(ele, struct uml_net_private, list);
		(*lp->close)(lp->fd, &lp->user);
	}
}

__exitcall(close_devices);

int setup_etheraddr(char *str, unsigned char *addr)
{
	char *end;
	int i;

	for(i=0;i<6;i++){
		addr[i] = simple_strtoul(str, &end, 16);
		if((end == str) ||
		   ((*end != ':') && (*end != ',') && (*end != '\0'))){
			printk(KERN_ERR 
			       "setup_etheraddr: failed to parse '%s' "
			       "as an ethernet address\n", str);
			return(-1);
		}
		str = end + 1;
	}
	if(addr[0] & 1){
		printk(KERN_ERR 
		       "Attempt to assign a broadcast ethernet address to a "
		       "device disallowed\n");
		return(-1);
	}
	return(0);
}

void dev_ip_addr(void *d, char *buf, char *bin_buf)
{
	struct net_device *dev = d;
	struct in_device *ip = dev->ip_ptr;
	struct in_ifaddr *in = ip->ifa_list;
	u32 addr = in->ifa_address;

	sprintf(buf, "%d.%d.%d.%d", addr & 0xff, (addr >> 8) & 0xff, 
		(addr >> 16) & 0xff, addr >> 24);
	if(bin_buf){
		bin_buf[0] = addr & 0xff;
		bin_buf[1] = (addr >> 8) & 0xff;
		bin_buf[2] = (addr >> 16) & 0xff;
		bin_buf[3] = addr >> 24;
	}
}

void set_ether_mac(void *d, unsigned char *addr)
{
	struct net_device *dev = d;

	memcpy(dev->dev_addr, addr, ETH_ALEN);	
}

struct sk_buff *ether_adjust_skb(struct sk_buff *skb, int extra)
{
	if((skb != NULL) && (skb_tailroom(skb) < extra)){
	  	struct sk_buff *skb2;

		skb2 = skb_copy_expand(skb, 0, extra, GFP_ATOMIC);
		dev_kfree_skb(skb);
		skb = skb2;
	}
	if(skb != NULL) skb_put(skb, extra);
	return(skb);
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
