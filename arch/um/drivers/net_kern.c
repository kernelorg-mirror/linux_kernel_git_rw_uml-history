/*
 * Copyright (C) 2001 Lennert Buytenhek (buytenh@gnu.org) and 
 * James Leu (jleu@mindspring.net).
 * Copyright (C) 2001 by various other people who didn't put their name here.
 * Licensed under the GPL.
 */

#include "linux/netdevice.h"
#include "linux/skbuff.h"
#include "linux/socket.h"
#include "linux/spinlock.h"
#include "linux/module.h"
#include "linux/init.h"
#include "linux/autoconf.h"
#include "linux/etherdevice.h"
#include "user_util.h"
#include "net_kern.h"
#include "net_user.h"
#include "slip.h"
#include "etap.h"

#ifdef CONFIG_NET_UMN
extern struct net_user_info umn_user_info;
extern struct net_kern_info umn_kern_info;
#endif

#ifdef CONFIG_NET_ETH
extern struct net_user_info ethertap_user_info;
extern struct net_kern_info ethertap_kern_info;
#endif

struct uml_net {
	struct net_user_info *user;
	struct net_kern_info *kern;
	int private_size;
} devices[] = {
#ifdef CONFIG_NET_UMN
	{
		user:		&umn_user_info,
		kern:		&umn_kern_info,
		private_size:	sizeof(struct slip_data)
	},
#endif
#ifdef CONFIG_NET_UMN
	{
		user:		&ethertap_user_info,
		kern:		&ethertap_kern_info,
		private_size:	sizeof(struct ethertap_data)
	},
#endif
};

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
	pkt_len = (*lp->read)(lp->fd, skb->mac.raw, dev->mtu, &lp->user);

	if(lp->adjust_input_skb){
		skb = (*lp->adjust_input_skb)(skb, &pkt_len);
		if(skb == NULL) return(0);
	}
	
	reactivate_fd(lp->fd);
	if (pkt_len >= 0) {
		skb_trim(skb, pkt_len);
		skb->protocol = (*lp->protocol)(skb);
		netif_rx(skb);

		lp->stats.rx_bytes += skb->len;
		lp->stats.rx_packets++;
		return 1;
	}

	kfree_skb(skb);
	lp->stats.rx_dropped++;
	return 0;
}

void uml_net_interrupt(int irq, void *dev_id, struct pt_regs *regs)
{
	struct net_device *dev = dev_id;
	struct uml_net_private *lp = dev->priv;
	int err;

	if (netif_running(dev)) {
		spin_lock(&lp->lock);
		while((err = uml_net_rx(dev)) == 0) ;
		if(err < 0) {
			dev->flags &= ~IFF_UP;
			netdev_state_change(dev);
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
		printk("uml_net_open: failed to get irq(%d)\n", err);
		(*lp->close)(lp->fd, &lp->user);
		lp->fd = -1;
		err = -ENETUNREACH;
	}

	lp->tl.data = (unsigned long) &lp->user;
	netif_start_queue(dev);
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

	free_irq_fd(dev);
	(*lp->close)(lp->fd, &lp->user);
	lp->fd = -1;
	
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

	if(lp->adjust_output_skb){
		skb = (*lp->adjust_output_skb)(skb);
		if(skb == NULL) return(0);
	}

	len = (*lp->write)(lp->fd, skb->data, skb->len, &lp->user);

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
		printk("uml_net_start_xmit: failed(%d)\n", len);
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

	dprintk("uml_net_user_timer_expire [%p]\n", conn);
	do_connect(conn);
#endif
}

int __init uml_net_probe(void)
{
	struct net_device *dev;
	struct uml_net_private *lp;
	int i;

	for(i = 0; i < sizeof(devices)/sizeof(devices[0]); i++){
		devices[i].private_size += sizeof(struct uml_net_private) + 
			sizeof(((struct uml_net_private *) 0)->user);
		dev = (*devices[i].kern->init)(devices[i].private_size);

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
		memset(&lp->stats, 0, sizeof(lp->stats));
		lp->fd = -1;
		lp->protocol = devices[i].kern->protocol;
		lp->set_mac = devices[i].kern->set_mac;
		lp->open = devices[i].user->open;
		lp->close = devices[i].user->close;
		lp->read = devices[i].user->read;
		lp->write = devices[i].user->write;
		lp->adjust_input_skb = devices[i].kern->adjust_input_skb;
		lp->adjust_output_skb = devices[i].kern->adjust_output_skb;
		lp->set_mtu = devices[i].user->set_mtu;
		
		if(devices[i].user->init) 
			(*devices[i].user->init)(&lp->user, dev);
	}
	return(0);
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
