#include "dnsrelay.h"

#include <string.h>

int dns_parse_question(const u8 *packet, int packet_len, Question *question)
{
    size_t pos = DNS_HEADER_LEN;
    size_t out = 0;

    if (packet_len < DNS_HEADER_LEN || read_u16(packet + 4) == 0) {
        return 0;
    }

    memset(question, 0, sizeof(*question));

    /*
     * RFC1035 4.1.2 规定：QNAME 由多个标签组成。
     * 每个标签前有 1 字节长度，域名最后用 0 长度标签结束。
     */
    while (pos < (size_t)packet_len) {
        u8 label_len = packet[pos++];

        if (label_len == 0) {
            break;
        }

        if ((label_len & 0xc0) != 0 || label_len > 63) {
            return 0;
        }

        if (pos + label_len > (size_t)packet_len || out + label_len + 1 > MAX_HOST_LEN) {
            return 0;
        }

        if (out != 0) {
            question->domain[out++] = '.';
        }
        memcpy(question->domain + out, packet + pos, label_len);
        out += label_len;
        pos += label_len;
    }

    if (pos + 4 > (size_t)packet_len || out == 0) {
        return 0;
    }

    question->domain[out] = '\0';
    lower_string(question->domain);
    question->qtype = read_u16(packet + pos);
    question->qclass = read_u16(packet + pos + 2);
    question->question_end = pos + 4;
    return 1;
}

int dns_build_name_error(const u8 *query, const Question *question, u8 *response)
{
    u16 flags;

    if (question->question_end > DNS_MAX_PACKET) {
        return 0;
    }

    memcpy(response, query, question->question_end);
    flags = read_u16(response + 2);
    flags &= 0x7900;                    /* 保留 OPCODE 和 RD */
    flags |= 0x8000 | 0x0400 | 0x0080;  /* 设置 QR、AA 和 RA */
    flags |= 0x0003;                    /* RCODE = 名字错误 */

    write_u16(response + 2, flags);
    write_u16(response + 4, 1);
    write_u16(response + 6, 0);
    write_u16(response + 8, 0);
    write_u16(response + 10, 0);
    return (int)question->question_end;
}

int dns_build_a_response(const u8 *query, const Question *question,
                         struct in_addr addr, u8 *response)
{
    size_t pos = question->question_end;
    u16 flags;

    if (pos + 16 > DNS_MAX_PACKET) {
        return 0;
    }

    memcpy(response, query, question->question_end);
    flags = read_u16(response + 2);
    flags &= 0x7900;                    /* 保留 OPCODE 和 RD */
    flags |= 0x8000 | 0x0400 | 0x0080;  /* 设置 QR、AA 和 RA */

    write_u16(response + 2, flags);
    write_u16(response + 4, 1);
    write_u16(response + 6, 1);
    write_u16(response + 8, 0);
    write_u16(response + 10, 0);

    /*
     * RFC1035 4.1.4 定义了域名压缩格式。
     * c00c 指向偏移量 12 的原始 QNAME，避免重复写入查询域名。
     */
    response[pos++] = 0xc0;
    response[pos++] = 0x0c;
    write_u16(response + pos, DNS_TYPE_A);
    pos += 2;
    write_u16(response + pos, DNS_CLASS_IN);
    pos += 2;
    write_u32(response + pos, 60);
    pos += 4;
    write_u16(response + pos, 4);
    pos += 2;
    memcpy(response + pos, &addr, 4);
    pos += 4;

    return (int)pos;
}
