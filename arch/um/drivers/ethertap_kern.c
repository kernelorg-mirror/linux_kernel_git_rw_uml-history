#include "linux/init.h"
#include "linux/netdevice.h"
#include "linux/etherdevice.h"
#include "net_kern.h"
#include "etap.h"

struct ethertap_data ethertap_priv = { 
	dev_name:	"tap0",
	addr: 		"192.168.0.252",
	gate_addr:	"192.168.0.251" 
};

static int ethertap_setup(char *str)
{
	if(*str++ != '='){
		printk("ethertap_setup : Expected '='\n");
		return(1);
	}
	ethertap_priv.dev_name = str;
	str = strchr(str, ',');
	if(str == NULL) return(1);
	*str++ = '\0';
	ethertap_priv.addr = str;
	str = strchr(str, ',');
	if(str == NULL) return(1);
	*str++ = '\0';
	ethertap_priv.gate_addr = str;
	return(1);
}

__setup("ethertap", ethertap_setup);

struct net_device *etap_init(int private_size)
{
	struct net_device *dev;
	struct uml_net_private *pri;
	struct ethertap_data *epri;

	dev = init_etherdev(NULL, private_size);
	if(dev == NULL) return(NULL);
	pri= dev->priv;
	epri = (struct ethertap_data *) pri->user;
	*epri = ethertap_priv;
	return(dev);
}

unsigned short etap_protocol(struct sk_buff *skb)
{
	return(eth_type_trans(skb, skb->dev));
}

int etap_set_mac(struct sockaddr *addr, void *data)
{
	struct ethertap_data *pri = data;
	struct net_device *dev = pri->dev;
	struct sockaddr *hwaddr = addr;

	memcpy(dev->dev_addr, hwaddr->sa_data, ETH_ALEN);

	return 0;
}

struct sk_buff *etap_adjust_skb_out(struct sk_buff *skb)
{
	if(skb_headroom(skb) < 2){
	  	struct sk_buff *skb2;

		skb2 = skb_realloc_headroom(skb, 2);
		dev_kfree_skb(skb);
		if (skb2 == NULL) return(NULL);
		skb = skb2;
	}
	skb_push(skb, 2);
	return(skb);
}

struct sk_buff *etap_adjust_skb_in(struct sk_buff *skb, int *len)
{
	skb_pull(skb, 2);
	*len -= 2;
	return(skb);
}

struct net_kern_info ethertap_kern_info = {
	init:			etap_init,
	protocol:		etap_protocol,
	set_mac:		etap_set_mac,
	adjust_input_skb:	etap_adjust_skb_in,
	adjust_output_skb:	etap_adjust_skb_out,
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
