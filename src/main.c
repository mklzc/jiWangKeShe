#include "dnsrelay.h"

#include <stdio.h>
#include <string.h>

static void print_usage(void)
{
    printf("usage: dnsrelay [-d | -dd] [dns-server-ipaddr] [filename]\n");
}

static int parse_args(int argc, char **argv, const char **dns_server,
                      const char **table_file, DebugLevel *debug_level)
{
    int arg = 1;

    *dns_server = DEFAULT_DNS_SERVER;
    *table_file = DEFAULT_TABLE_FILE;
    *debug_level = DEBUG_NONE;

    if (arg < argc && strcmp(argv[arg], "-d") == 0) {
        *debug_level = DEBUG_BRIEF;
        arg++;
    } else if (arg < argc && strcmp(argv[arg], "-dd") == 0) {
        *debug_level = DEBUG_VERBOSE;
        arg++;
    }

    if (arg < argc) {
        *dns_server = argv[arg++];
    }
    if (arg < argc) {
        *table_file = argv[arg++];
    }
    if (arg != argc) {
        print_usage();
        return 0;
    }

    return 1;
}

int main(int argc, char **argv)
{
    const char *dns_server;
    const char *table_file;
    DebugLevel debug_level;

    if (!parse_args(argc, argv, &dns_server, &table_file, &debug_level)) {
        return 1;
    }

    return run_dns_relay(dns_server, table_file, debug_level);
}
