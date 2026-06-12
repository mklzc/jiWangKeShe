#include "dnsrelay.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

static int parse_action(const char *s, HostAction *action)
{
    if (strcmp(s, "block") == 0) {
        *action = HOST_ACTION_BLOCK;
        return 1;
    }
    if (strcmp(s, "resolve") == 0) {
        *action = HOST_ACTION_RESOLVE;
        return 1;
    }
    if (strcmp(s, "forward") == 0) {
        *action = HOST_ACTION_FORWARD;
        return 1;
    }

    return 0;
}

int load_host_table(const char *filename, HostTable *table)
{
    FILE *fp;
    char line[512];

    memset(table, 0, sizeof(*table));
    fp = fopen(filename, "r");
    if (!fp) {
        fprintf(stderr, "cannot open table file %s: %s\n", filename, strerror(errno));
        return 0;
    }

    while (fgets(line, sizeof(line), fp)) {
        char ip[64];
        char domain[MAX_HOST_LEN + 1];
        char action_text[32];
        HostEntry *entry;
        int fields;
        trim_line(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        fields = sscanf(line, "%63s %255s %31s", ip, domain, action_text);
        if (fields != 3) {
            continue;
        }

        if (table->count >= MAX_TABLE_ENTRIES) {
            fprintf(stderr, "table entry limit reached: %d\n", MAX_TABLE_ENTRIES);
            break;
        }

        entry = &table->entries[table->count];
        entry->action = HOST_ACTION_RESOLVE;
        entry->addr.s_addr = 0;

        lower_string(ip);
        lower_string(domain);
        lower_string(action_text);

        if (inet_pton(AF_INET, ip, &entry->addr) != 1) {
            continue;
        }
        if (!parse_action(action_text, &entry->action)) {
            continue;
        }

        strcpy(entry->domain, domain);
        lower_string(entry->domain);
        table->count++;
    }

    fclose(fp);
    return 1;
}

const HostEntry *find_host_entry(const HostTable *table, const char *domain)
{
    size_t i;

    for (i = 0; i < table->count; ++i) {
        if (strcmp(table->entries[i].domain, domain) == 0) {
            return &table->entries[i];
        }
    }

    return NULL;
}
