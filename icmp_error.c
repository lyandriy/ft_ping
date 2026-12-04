#include "ping.h"

typedef struct s_icmp_msg
{
    int         type;
    int         code;
    const char  *msg;
}   t_icmp_msg;

/* Same texts as inetutils-2.0 */
static const t_icmp_msg g_icmp_msgs[] = {
    {ICMP_DEST_UNREACH, ICMP_NET_UNREACH, "Destination Net Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_HOST_UNREACH, "Destination Host Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_PROT_UNREACH, "Destination Protocol Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_PORT_UNREACH, "Destination Port Unreachable"},
    {ICMP_DEST_UNREACH, ICMP_FRAG_NEEDED, "Fragmentation needed and DF set"},
    {ICMP_DEST_UNREACH, ICMP_SR_FAILED, "Source Route Failed"},
    {ICMP_DEST_UNREACH, ICMP_NET_UNKNOWN, "Network Unknown"},
    {ICMP_DEST_UNREACH, ICMP_HOST_UNKNOWN, "Host Unknown"},
    {ICMP_DEST_UNREACH, ICMP_HOST_ISOLATED, "Host Isolated"},
    {ICMP_DEST_UNREACH, ICMP_NET_UNR_TOS, "Destination Network Unreachable At This TOS"},
    {ICMP_DEST_UNREACH, ICMP_HOST_UNR_TOS, "Destination Host Unreachable At This TOS"},
    {ICMP_DEST_UNREACH, ICMP_PKT_FILTERED, "Packet Filtered"},
    {ICMP_DEST_UNREACH, ICMP_PREC_VIOLATION, "Precedence Violation"},
    {ICMP_DEST_UNREACH, ICMP_PREC_CUTOFF, "Precedence Cutoff"},
    {ICMP_REDIRECT, ICMP_REDIR_NET, "Redirect Network"},
    {ICMP_REDIRECT, ICMP_REDIR_HOST, "Redirect Host"},
    {ICMP_REDIRECT, ICMP_REDIR_NETTOS, "Redirect Type of Service and Network"},
    {ICMP_REDIRECT, ICMP_REDIR_HOSTTOS, "Redirect Type of Service and Host"},
    {ICMP_TIME_EXCEEDED, ICMP_EXC_TTL, "Time to live exceeded"},
    {ICMP_TIME_EXCEEDED, ICMP_EXC_FRAGTIME, "Frag reassembly time exceeded"},
};

static void print_icmp_msg(int type, int code)
{
    size_t  i;

    if (type == ICMP_SOURCE_QUENCH)
    {
        printf("Source Quench\n");
        return ;
    }
    if (type == ICMP_PARAMETERPROB)
    {
        printf("Parameter problem\n");
        return ;
    }
    i = 0;
    while (i < sizeof(g_icmp_msgs) / sizeof(g_icmp_msgs[0]))
    {
        if (g_icmp_msgs[i].type == type && g_icmp_msgs[i].code == code)
        {
            printf("%s\n", g_icmp_msgs[i].msg);
            return ;
        }
        i++;
    }
    if (type == ICMP_DEST_UNREACH)
        printf("Dest Unreachable, Unknown Code: %d\n", code);
    else if (type == ICMP_REDIRECT)
        printf("Redirect, Unknown Code: %d\n", code);
    else
        printf("Time exceeded, Unknown Code: %d\n", code);
}

/* -v: dump of the original IP header (the one we sent) and its ICMP header */
static void print_ip_dump(struct ip *ip)
{
    uint8_t *p;
    uint8_t *icmp;
    int     hlen;
    int     i;

    p = (uint8_t *)ip;
    hlen = ip->ip_hl << 2;
    printf("IP Hdr Dump:\n ");
    i = 0;
    while (i < (int)sizeof(struct ip))
    {
        printf("%02x%s", p[i], (i % 2) ? " " : "");
        i++;
    }
    printf("\n");
    printf("Vr HL TOS  Len   ID Flg  off TTL Pro  cks      Src\tDst\tData\n");
    printf(" %1x  %1x  %02x", ip->ip_v, ip->ip_hl, ip->ip_tos);
    printf(" %04x %04x", (ip->ip_len > 0x2000) ? ntohs(ip->ip_len) : ip->ip_len,
           ntohs(ip->ip_id));
    printf("   %1x %04x", (ntohs(ip->ip_off) & 0xe000) >> 13,
           ntohs(ip->ip_off) & 0x1fff);
    printf("  %02x  %02x %04x", ip->ip_ttl, ip->ip_p, ntohs(ip->ip_sum));
    printf(" %s ", inet_ntoa(ip->ip_src));
    printf(" %s ", inet_ntoa(ip->ip_dst));
    i = sizeof(struct ip);
    while (i < hlen)
        printf("%02x", p[i++]);
    printf("\n");

    icmp = p + hlen;
    printf("ICMP: type %u, code %u, size %u", icmp[0], icmp[1],
           ntohs(ip->ip_len) - hlen);
    if (icmp[0] == ICMP_ECHOREPLY || icmp[0] == ICMP_ECHO)
        printf(", id 0x%04x, seq 0x%04x", icmp[4] * 256 + icmp[5],
               icmp[6] * 256 + icmp[7]);
    printf("\n");
}

static int is_error_type(int type)
{
    return (type == ICMP_DEST_UNREACH || type == ICMP_SOURCE_QUENCH
        || type == ICMP_REDIRECT || type == ICMP_TIME_EXCEEDED
        || type == ICMP_PARAMETERPROB);
}

/*
** An ICMP error message carries, after its own 8-byte header, the IP header
** and the first 8 bytes of the packet that caused it: our Echo Request.
** [ IP | ICMP error (8) | original IP | original ICMP (8) ]
*/
void handle_icmp_error(uint8_t *buf, int bytes, int ip_hdr_len,
                       const char *from_ip)
{
    struct icmphdr  *icmp;
    struct ip       *orig_ip;
    struct icmphdr  *orig_icmp;
    int             orig_hlen;

    icmp = (struct icmphdr *)(buf + ip_hdr_len);
    if (!is_error_type(icmp->type))
        return ;
    if (bytes < ip_hdr_len + ICMP_HEADER_SIZE + (int)sizeof(struct ip))
        return ;
    orig_ip = (struct ip *)(buf + ip_hdr_len + ICMP_HEADER_SIZE);
    orig_hlen = orig_ip->ip_hl << 2;
    if (orig_hlen < (int)sizeof(struct ip)
        || bytes < ip_hdr_len + ICMP_HEADER_SIZE + orig_hlen + ICMP_HEADER_SIZE)
        return ;
    orig_icmp = (struct icmphdr *)((uint8_t *)orig_ip + orig_hlen);
    /* Only errors caused by OUR pings */
    if (orig_icmp->type != ICMP_ECHO
        || ntohs(orig_icmp->un.echo.id) != (uint16_t)(g_cfg.pid & 0xffff))
        return ;

    printf("%d bytes from %s: ", bytes - ip_hdr_len, from_ip);
    print_icmp_msg(icmp->type, icmp->code);
    if (g_cfg.verbose)
        print_ip_dump(orig_ip);
}
