#include <linux/config.h>
#include <linux/module.h>

#include <linux/kernel.h>
#include <linux/malloc.h>
#include <linux/init.h>

#include <linux/netdevice.h>
#include <linux/etherdevice.h>
#include <linux/skbuff.h>
#include <linux/spinlock.h>
#include <linux/in.h>

#include "user_util.h"
#include "eth_net.h"

extern int uml_net_user_close(int);
extern int uml_net_user_open(struct sockaddr *, void *, int);
extern int uml_net_user_join(int, int);
extern int uml_net_user_tx(int, char *, int);
extern int uml_net_user_rx(int, char *, int);

static unsigned char broadcast[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
static struct net_device *uml_net_dev = NULL;
static int uml_net_count = 0;

#define MAX_UNITS		8

struct uml_net_private {
	spinlock_t lock;
	int socket;
	struct net_device_stats stats;
	struct net_device *next;
	struct sockaddr addr;
};

static int uml_net_rx(struct net_device *);
static int uml_net_open(struct net_device *);
static int uml_net_close(struct net_device *);
void uml_net_interrupt(int, void *, struct pt_regs *);
static int uml_net_set_mac(struct net_device *, void *);
static void uml_net_tx_timeout(struct net_device *dev);
static void uml_net_set_multicast_list(struct net_device *);
static int uml_net_ioctl(struct net_device *, struct ifreq *, int);
static int uml_net_start_xmit(struct sk_buff *, struct net_device *);
static struct net_device_stats *uml_net_get_stats(struct net_device *);

// static int irqs[4] = { 4, 5, 6, 7 };

int __init uml_net_probe(void)
{
	struct net_device *dev = NULL;
	struct uml_net_private *lp;
	struct sockaddr_in *sin;
	char *priv;
	int i;

	for (i = 0; i < 4; i++) {

		dev = init_etherdev(NULL, 0);

		if (dev == NULL)
			return -ENOMEM;

		printk("User-mode Linux network interface 0.005 (%s)\n",
		       dev->name);

		// dev->irq = irqs[i];
		dev->irq = UM_ETH_IRQ;
		request_irq(dev->irq, uml_net_interrupt,
			    SA_INTERRUPT | SA_SHIRQ, "um-eth", dev);
//			    SA_INTERRUPT, "um-eth", dev);
		uml_net_count++;

		if (uml_net_count >= MAX_UNITS) {
			printk("ERROR: increase UML MAX_UNITS\n");
			return -ENOMEM;
		}

		if ((priv = kmalloc(sizeof(struct uml_net_private) + 15,
				    GFP_KERNEL)) == NULL)
			return -ENOMEM;

		lp = (struct uml_net_private *)(((unsigned long)priv +
						 15) & ~15);

		memset(lp, 0, sizeof(struct uml_net_private));
		sin = (struct sockaddr_in *)&lp->addr;

		sin->sin_family = AF_INET;
		sin->sin_port = htons(UML_NET_PORT);
		sin->sin_addr.s_addr = htonl(INADDR_LOOPBACK);

		dev->priv = lp;
		dev->open = uml_net_open;
		dev->hard_start_xmit = uml_net_start_xmit;
		dev->stop = uml_net_close;
		dev->get_stats = uml_net_get_stats;
		dev->set_multicast_list = uml_net_set_multicast_list;
		dev->tx_timeout = uml_net_tx_timeout;
		dev->set_mac_address = uml_net_set_mac;
		dev->do_ioctl = uml_net_ioctl;
		dev->watchdog_timeo = (HZ >> 1);
		lp->next = uml_net_dev;
		uml_net_dev = dev;
		spin_lock_init(&lp->lock);

		/* Fill in the generic fields of the device structure. */
		ether_setup(dev);

	}
	return 0;
}

static int uml_net_ioctl(struct net_device *dev, struct ifreq *ifr, int cmd)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	int result = -1;

	switch (cmd) {
	case SIOCDEVPRIVATE:
	{
		/* setting net number */
		result = uml_net_user_join(lp->socket, ifr->ifr_flags);
		break;
	}
	case SIOCDEVPRIVATE + 1:
	{
		/* setting addr of where to connet to */
		memcpy(&lp->addr, &ifr->ifr_addr, sizeof(struct sockaddr));
		result = 0;
		break;
	}
	}
	return result;
}

static int uml_net_open(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;

	lp->socket = uml_net_user_open(&lp->addr, (void *)dev, dev->irq);
	if (lp->socket < 0) {
		printk("uml_net_open: failed(%d)\n", lp->socket);
		lp->socket = 0;
		return -1;
	}
	netif_start_queue(dev);

	MOD_INC_USE_COUNT;

	return 0;
}

static void uml_net_tx_timeout(struct net_device *dev)
{
	printk("uml_net_tx_timeout enter\n");

	dev->trans_start = jiffies;
	netif_wake_queue(dev);

	printk("uml_net_tx_timeout exit\n");
}

static int uml_net_set_mac(struct net_device *dev, void *addr)
{
	struct sockaddr *hwaddr = (struct sockaddr *)addr;

	memcpy(dev->dev_addr, hwaddr->sa_data, ETH_ALEN);

	return 0;
}

#ifdef notdef
static int uml_net_start_xmit(struct sk_buff *skb, struct net_device *dev)
{
        struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
        unsigned long flags;
        int size;

        netif_stop_queue(dev);

        spin_lock_irqsave(&lp->lock, flags);

        size = uml_net_user_tx(lp->socket, skb->data, skb->len);
        if (size == skb->len) {
                lp->stats.tx_packets++;
                lp->stats.tx_bytes += skb->len;
                dev->trans_start = jiffies;
                netif_start_queue(dev);
                netif_wake_queue(dev);
        } else {
                printk("uml_net_start_xmit: failed(%d)\n", size);
        }

        spin_unlock_irqrestore(&lp->lock, flags);

        dev_kfree_skb(skb);

        return 0;
}
#endif
static int uml_net_start_xmit(struct sk_buff *skb, struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	unsigned long flags;
	int retval = -1;
	int size;

	netif_stop_queue(dev);

	spin_lock_irqsave(&lp->lock, flags);

	size = uml_net_user_tx(lp->socket, skb->data, skb->len);
	if (size == skb->len) {
		lp->stats.tx_packets++;
		lp->stats.tx_bytes += skb->len;
		dev->trans_start = jiffies;
		netif_start_queue(dev);
		retval = 0;
	} else {
		printk("uml_net_start_xmit: failed(%d)\n", size);
		uml_net_close(dev);
	}

	/* this is normally done in the interrupt when tx finishes */
	if (retval == 0)
		netif_wake_queue(dev);

	spin_unlock_irqrestore(&lp->lock, flags);

	dev_kfree_skb(skb);

	return retval;
}

void uml_net_interrupt(int irq, void *dev_id, struct pt_regs *regs)
{
	struct net_device *dev = (struct net_device *)dev_id;
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	int retval = 0;

	spin_lock(&lp->lock);

	while ((retval = uml_net_rx(dev)) > 0);

	if (retval == 0) {
		uml_net_close(dev);
	}
	spin_unlock(&lp->lock);
}

static int uml_net_rx(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	unsigned char buffer[MAX_PACKET];
	struct dev_mc_list *dmi;
	struct sk_buff *skb;
	int pkt_len = 0;
	int i;

	if ((pkt_len = uml_net_user_rx(lp->socket, buffer, MAX_PACKET)) > 0) {
		/*
		 * look at the dev flags and the dest MAC to determin if this
		 * frame is for us
		 */
		if ((dev->flags & IFF_PROMISC) ||		/* PROMISC  */
		    (!memcmp(buffer, dev->dev_addr, ETH_ALEN)) ||/* our MAC? */
		    (!memcmp(buffer, broadcast, ETH_ALEN)))	/* broadcast */
			goto uml_net_rx_accept;

		if (!((*buffer) & 0x01))			/* multicast */
			goto uml_net_rx_drop;
		/* ---------------  Only multicast past here ---------------- */

		if (dev->flags & IFF_ALLMULTI)			/* all multi */
			goto uml_net_rx_accept;

		/*
		 * check the muticast table stored in the dev structure
		 */
		dmi = dev->mc_list;
		for (i = 0; i < dev->mc_count; i++) {
			if (!memcmp(buffer, dmi->dmi_addr, ETH_ALEN))
				goto uml_net_rx_accept;
			dmi = dmi->next;
		}
		goto uml_net_rx_drop;				/* No match */

uml_net_rx_accept:
		if ((skb = dev_alloc_skb(MAX_PACKET)) != NULL) {
			skb->dev = dev;
			skb_reserve(skb, 2);
			skb_put(skb, pkt_len);
			eth_copy_and_sum(skb, buffer, pkt_len, 0);

			skb->protocol = eth_type_trans(skb, dev);
			netif_rx(skb);

			lp->stats.rx_bytes += skb->len;
			lp->stats.rx_packets++;
		}
	}
	return pkt_len;

uml_net_rx_drop:
	lp->stats.rx_dropped++;
	return pkt_len;
}

static int uml_net_close(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;

	netif_stop_queue(dev);

	uml_net_user_close(lp->socket);
	lp->socket = 0;
	dev->flags &= (~IFF_UP);
	free_irq(dev->irq, dev);

	MOD_DEC_USE_COUNT;
	return 0;
}

static struct net_device_stats *uml_net_get_stats(struct net_device *dev)
{
	struct uml_net_private *lp = (struct uml_net_private *)dev->priv;
	return &lp->stats;
}

static void uml_net_set_multicast_list(struct net_device *dev)
{
	if (dev->flags & IFF_PROMISC) {
		printk("%s: Promiscuous mode enabled.\n", dev->name);
	}
}
