#include "dnsrelay.h"

#include <stdio.h>
#include <string.h>

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

static int init_socket(SOCKET *sock, struct sockaddr_in *upstream,
                       const char *dns_server)
{
    struct sockaddr_in local;

    *sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (*sock == INVALID_SOCKET) {
        fprintf(stderr, "socket failed: %d\n", WSAGetLastError());
        return 0;
    }

    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons(DNS_PORT);

    if (bind(*sock, (struct sockaddr *)&local, sizeof(local)) == SOCKET_ERROR) {
        fprintf(stderr, "bind UDP port %d failed: %d\n", DNS_PORT, WSAGetLastError());
        closesocket(*sock);
        return 0;
    }

    memset(upstream, 0, sizeof(*upstream));
    upstream->sin_family = AF_INET;
    upstream->sin_port = htons(DNS_UPSTREAM_PORT);
    if (inet_pton(AF_INET, dns_server, &upstream->sin_addr) != 1) {
        fprintf(stderr, "invalid DNS server address: %s\n", dns_server);
        closesocket(*sock);
        return 0;
    }

    return 1;
}

static int same_endpoint(const struct sockaddr_in *a, const struct sockaddr_in *b)
{
    return a->sin_family == b->sin_family &&
           a->sin_addr.s_addr == b->sin_addr.s_addr &&
           a->sin_port == b->sin_port;
}

static void handle_upstream_response(SOCKET sock, u8 *packet, int len,
                                     PendingQuery *pending)
{
    u16 relay_id;
    PendingQuery *item;

    if (len < DNS_HEADER_LEN) {
        return;
    }

    relay_id = read_u16(packet);
    item = pending_find_by_id(pending, relay_id);
    if (!item) {
        debug_log(DEBUG_BRIEF, "late or unknown response: id=%u\n", relay_id);
        return;
    }

    write_u16(packet, item->client_id);
    sendto(sock, (const char *)packet, len, 0,
           (struct sockaddr *)&item->client_addr, sizeof(item->client_addr));
    debug_log(DEBUG_BRIEF, "relay response: id=%u domain=%s\n",
              item->client_id, item->domain);
    item->used = 0;
}

static void forward_to_upstream(SOCKET sock, u8 *packet, int len,
                                const struct sockaddr_in *client,
                                const struct sockaddr_in *upstream,
                                PendingQuery *pending,
                                u16 *id_seed,
                                const Question *question)
{
    PendingQuery *item = pending_alloc(pending);
    u16 client_id = read_u16(packet);
    u16 relay_id;

    if (!item) {
        debug_log(DEBUG_BRIEF, "pending table full, drop: %s\n", question->domain);
        return;
    }

    /*
     * relay_id 发给外部 DNS 服务器。
     * 外部响应返回后，再恢复客户端原始 ID。
     */
    relay_id = pending_next_id(pending, id_seed);
    write_u16(packet, relay_id);

    memset(item, 0, sizeof(*item));
    item->used = 1;
    item->relay_id = relay_id;
    item->client_id = client_id;
    item->client_addr = *client;
    item->sent_at = time(NULL);
    strcpy(item->domain, question->domain);

    sendto(sock, (const char *)packet, len, 0,
           (const struct sockaddr *)upstream, sizeof(*upstream));
    debug_log(DEBUG_BRIEF, "forward: client_id=%u relay_id=%u domain=%s\n",
              client_id, relay_id, question->domain);
}

static void answer_from_table(SOCKET sock, const u8 *packet,
                              const struct sockaddr_in *client,
                              const Question *question,
                              const HostEntry *entry)
{
    u8 response[DNS_MAX_PACKET];
    int response_len;

    if (entry->action == HOST_ACTION_BLOCK) {
        response_len = dns_build_name_error(packet, question, response);
        debug_log(DEBUG_BRIEF, "blocked: %s\n", question->domain);
    } else {
        response_len = dns_build_a_response(packet, question, entry->addr, response);
        debug_log(DEBUG_BRIEF, "local answer: %s\n", question->domain);
    }

    if (response_len > 0) {
        sendto(sock, (const char *)response, response_len, 0,
               (const struct sockaddr *)client, sizeof(*client));
    }
}

static void handle_client_query(SOCKET sock, u8 *packet, int len,
                                const struct sockaddr_in *client,
                                const struct sockaddr_in *upstream,
                                const HostTable *table,
                                PendingQuery *pending,
                                u16 *id_seed)
{
    Question question;
    const HostEntry *entry;

    if (!dns_parse_question(packet, len, &question)) {
        debug_log(DEBUG_BRIEF, "drop malformed query\n");
        return;
    }

    debug_log(DEBUG_BRIEF, "query: id=%u domain=%s type=%u class=%u\n",
              read_u16(packet), question.domain, question.qtype, question.qclass);

    entry = find_host_entry(table, question.domain);
    if (entry) {
        if (entry->action == HOST_ACTION_FORWARD) {
            forward_to_upstream(sock, packet, len, client, upstream, pending,
                                id_seed, &question);
            return;
        }

        if (entry->action == HOST_ACTION_BLOCK) {
            answer_from_table(sock, packet, client, &question, entry);
            return;
        }

        if (question.qtype == DNS_TYPE_A && question.qclass == DNS_CLASS_IN) {
            answer_from_table(sock, packet, client, &question, entry);
            return;
        }
    }

    forward_to_upstream(sock, packet, len, client, upstream, pending,
                        id_seed, &question);
}

int run_dns_relay(const char *dns_server, const char *table_file,
                  DebugLevel debug_level)
{
    HostTable table;
    PendingQuery pending[MAX_PENDING];
    struct sockaddr_in upstream;
    SOCKET sock;
    WSADATA wsa;
    u16 id_seed = (u16)time(NULL);

    set_debug_level(debug_level);

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed\n");
        return 1;
    }

    if (!load_host_table(table_file, &table)) {
        WSACleanup();
        return 1;
    }

    if (!init_socket(&sock, &upstream, dns_server)) {
        WSACleanup();
        return 1;
    }

    memset(pending, 0, sizeof(pending));
    printf("dnsrelay started: listen=0.0.0.0:%d upstream=%s table=%s entries=%u\n",
           DNS_PORT, dns_server, table_file, (unsigned)table.count);

    for (;;) {
        fd_set readfds;
        struct timeval tv;
        struct sockaddr_in from;
        int from_len = sizeof(from);
        u8 packet[DNS_MAX_PACKET];
        int ready;
        int len;

        FD_ZERO(&readfds);
        FD_SET(sock, &readfds);
        tv.tv_sec = 1;
        tv.tv_usec = 0;

        ready = select(0, &readfds, NULL, NULL, &tv);
        if (ready == SOCKET_ERROR) {
            fprintf(stderr, "select failed: %d\n", WSAGetLastError());
            break;
        }

        pending_cleanup(pending);
        if (ready == 0) {
            continue;
        }

        len = recvfrom(sock, (char *)packet, sizeof(packet), 0,
                       (struct sockaddr *)&from, &from_len);
        if (len == SOCKET_ERROR) {
            fprintf(stderr, "recvfrom failed: %d\n", WSAGetLastError());
            continue;
        }

        if (same_endpoint(&from, &upstream)) {
            handle_upstream_response(sock, packet, len, pending);
        } else {
            handle_client_query(sock, packet, len, &from, &upstream, &table,
                                pending, &id_seed);
        }
    }

    closesocket(sock);
    WSACleanup();
    return 0;
}
