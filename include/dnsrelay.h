#ifndef DNSRELAY_H
#define DNSRELAY_H

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0600

#include <winsock2.h>
#include <ws2tcpip.h>

#include <stddef.h>
#include <time.h>

#ifndef DNS_PORT
#define DNS_PORT 53
#endif

#define DNS_UPSTREAM_PORT 53
#define DNS_MAX_PACKET 512
#define DNS_HEADER_LEN 12
#define DNS_TYPE_A 1
#define DNS_CLASS_IN 1
#define DEFAULT_DNS_SERVER "202.106.0.20"
#define DEFAULT_TABLE_FILE "docs\\reference\\dnsrelay.txt"
#define MAX_HOST_LEN 255
#define MAX_TABLE_ENTRIES 4096
#define MAX_PENDING 1024
#define PENDING_TIMEOUT_SEC 5

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;

typedef enum {
    DEBUG_NONE = 0,
    DEBUG_BRIEF = 1,
    DEBUG_VERBOSE = 2
} DebugLevel;

typedef enum {
    HOST_ACTION_RESOLVE = 0,
    HOST_ACTION_BLOCK = 1,
    HOST_ACTION_FORWARD = 2
} HostAction;

typedef struct {
    char domain[MAX_HOST_LEN + 1];
    struct in_addr addr;
    HostAction action;
} HostEntry;

typedef struct {
    HostEntry entries[MAX_TABLE_ENTRIES];
    size_t count;
} HostTable;

typedef struct {
    int used;
    u16 relay_id;
    u16 client_id;
    struct sockaddr_in client_addr;
    time_t sent_at;
    char domain[MAX_HOST_LEN + 1];
} PendingQuery;

typedef struct {
    char domain[MAX_HOST_LEN + 1];
    u16 qtype;
    u16 qclass;
    size_t question_end;
} Question;

void set_debug_level(DebugLevel level);
void debug_log(DebugLevel level, const char *fmt, ...);

u16 read_u16(const u8 *p);
void write_u16(u8 *p, u16 v);
void write_u32(u8 *p, u32 v);
void lower_string(char *s);
void trim_line(char *s);

int load_host_table(const char *filename, HostTable *table);
const HostEntry *find_host_entry(const HostTable *table, const char *domain);

int dns_parse_question(const u8 *packet, int packet_len, Question *question);
int dns_build_name_error(const u8 *query, const Question *question, u8 *response);
int dns_build_a_response(const u8 *query, const Question *question,
                         struct in_addr addr, u8 *response);

PendingQuery *pending_find_by_id(PendingQuery *pending, u16 relay_id);
PendingQuery *pending_alloc(PendingQuery *pending);
void pending_cleanup(PendingQuery *pending);
u16 pending_next_id(PendingQuery *pending, u16 *seed);

int run_dns_relay(const char *dns_server, const char *table_file,
                  DebugLevel debug_level);

#endif
