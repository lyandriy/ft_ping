#include "ping.h"

t_ping_cfg              g_cfg;
volatile sig_atomic_t   g_running = 1;


static void init_cfg(void)
{
    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.sockfd = -1;
    g_cfg.verbose = 0;
    g_cfg.ttl = DEFAULTT_TTL;
    g_cfg.seq = 0;
    g_cfg.pid = getpid();
    g_cfg.stats.rtt_min = 1e9;
    g_cfg.stats.rtt_max = 0.0;
}

/* Same messages and exit code (64 = EX_USAGE) as inetutils-2.0 */
static void usage_error(const char *msg, const char *arg)
{
    fprintf(stderr, "ft_ping: ");
    fprintf(stderr, msg, arg);
    fprintf(stderr, "\nTry 'ft_ping --help' or 'ft_ping --usage'"
                    " for more information.\n");
    exit(EX_USAGE);
}

/* Short options can be grouped: -v? is the same as -v -? */
static void parse_short_opts(const char *arg)
{
    char    opt[2];
    int     j;

    j = 1;
    while (arg[j])
    {
        if (arg[j] == 'v')
            g_cfg.verbose = 1;
        else if (arg[j] == '?')
        {
            print_man();
            exit(0);
        }
        else
        {
            opt[0] = arg[j];
            opt[1] = '\0';
            usage_error("invalid option -- '%s'", opt);
        }
        j++;
    }
}

static void parse_args(int argc, char **argv)
{
    int i;

    i = 1;
    while (i < argc)
    {
        if (strcmp(argv[i], "--help") == 0)
        {
            print_man();
            exit(0);
        }
        else if (strcmp(argv[i], "--usage") == 0)
        {
            printf("Usage: ft_ping [-v?] [--verbose] [--help] [--usage] HOST ...\n");
            exit(0);
        }
        else if (strcmp(argv[i], "--verbose") == 0)
            g_cfg.verbose = 1;
        else if (strncmp(argv[i], "--", 2) == 0)
            usage_error("unrecognized option '%s'", argv[i]);
        else if (argv[i][0] == '-' && argv[i][1] != '\0')
            parse_short_opts(argv[i]);
        else if (g_cfg.dest_str)
            usage_error("only one host is supported: '%s'", argv[i]);
        else
            g_cfg.dest_str = argv[i];
        i++;
    }
    if (!g_cfg.dest_str)
        usage_error("missing host operand%s", "");
}

int main(int argc, char **argv)
{
    init_cfg();
    parse_args(argc, argv);

    /*open socket*/
    g_cfg.sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (g_cfg.sockfd == -1)
        err(EX_OSERR, "socket");

    /*Set TTL*/
    if (setsockopt(g_cfg.sockfd, IPPROTO_IP, IP_TTL, &g_cfg.ttl, sizeof(g_cfg.ttl)) < 0)
        err(EX_OSERR, "setsockopt TTL");

    /*GET TIME*/
    struct timeval tv = {1, 0};
    if (setsockopt(g_cfg.sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0)
        err(EX_OSERR, "setsockopt SO_RCVTIMEO");

    /*dest convert IPv4*/
    resolve_host(g_cfg.dest_str);

    signal(SIGINT, handle_sigint);

    /*print first line of ping*/
    printf("PING %s (%s): %d data bytes", g_cfg.dest_hostname, g_cfg.dest_ip, PING_PACKET_SIZE);
    if (g_cfg.verbose)
        printf(", id 0x%04x = %u", (unsigned)g_cfg.pid & 0xffff, (unsigned)g_cfg.pid & 0xffff);
    printf("\n");

    /*send pakages*/
    ping_loop();

    print_stats();

    close(g_cfg.sockfd);
    return (g_cfg.stats.packets_recv == 0 ? 1 : 0);
}
