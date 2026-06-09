# DNS 中继服务器验收总结

## 1. 课程设计要求完成度

本项目已完成课程资料中“DNS 中继服务器”的核心要求。

### 1.1 DNS 服务器基本功能

程序使用 C 语言和 Winsock2 编写，基于 UDP Socket 接收和发送 DNS 报文。

正式版本默认监听 DNS 标准端口：

```text
UDP 53
```

客户端将 DNS 服务器设置为 `127.0.0.1` 后，系统中的 `nslookup`、`ping`、浏览器等程序发出的 DNS 查询可以进入本程序处理。

### 1.2 本地域名表读取

程序读取课程资料提供的 `IP 地址-域名` 对照表：

```text
docs\reference\dnsrelay.txt
```

配置文件每行格式为：

```text
IP地址 域名
```

例如：

```text
0.0.0.0 test0
11.111.11.111 test1
22.22.222.222 test2
```

程序启动时将配置表读入内存，并将域名统一转换为小写，便于匹配。

### 1.3 普通 IP 本地应答

当查询域名在本地表中存在，且对应 IP 不是 `0.0.0.0` 时，程序直接构造 DNS A 记录响应并返回给客户端。

示例：

```text
11.111.11.111 test1
```

查询：

```powershell
nslookup test1 127.0.0.1
```

预期结果：

```text
test1 -> 11.111.11.111
```

该功能对应课程要求中的“服务器功能”。

### 1.4 不良网站拦截

当查询域名在本地表中存在，且对应 IP 为 `0.0.0.0` 时，程序返回 DNS 名字错误响应。

DNS 响应码：

```text
RCODE = 3
```

含义：

```text
Name Error / 域名不存在
```

示例：

```text
0.0.0.0 test0
```

查询：

```powershell
nslookup test0 127.0.0.1
```

预期结果：

```text
域名不存在
```

该功能对应课程要求中的“不良网站拦截功能”。

### 1.5 外部 DNS 中继

当查询域名在本地表中不存在时，程序将 DNS 查询转发给外部 DNS 服务器。

外部 DNS 服务器可以通过命令行参数指定：

```powershell
.\dnsrelay.exe -d 8.8.8.8 docs\reference\dnsrelay.txt
```

如果不指定，默认外部 DNS 服务器为：

```text
202.106.0.20
```

程序收到外部 DNS 响应后，会将响应转发回原客户端。

该功能对应课程要求中的“中继功能”。

### 1.6 多客户端并发与 ID 转换

DNS 报文头部中的 ID 字段用于匹配查询和响应。多个客户端可能同时发起查询，如果直接将客户端原始 ID 转发给外部 DNS，可能出现 ID 冲突。

本项目使用 pending 表记录中继请求：

```text
relay_id -> client_id + client_addr
```

处理流程：

1. 收到客户端查询。
2. 保存客户端原始 ID 和客户端地址。
3. 生成新的 relay ID。
4. 将 relay ID 写入转发给外部 DNS 的报文。
5. 外部响应返回后，根据 relay ID 找到原客户端。
6. 将 DNS 响应 ID 改回客户端原始 ID。
7. 将响应发送回原客户端。

该功能对应课程资料中特别强调的“多个计算机上的客户端同时查询，需要进行消息 ID 的转换”。

### 1.7 UDP 超时处理

DNS 基于 UDP 时可能出现丢包、外部 DNS 不响应或响应迟到。

本项目为中继请求记录发送时间，并定期清理超过超时时间的 pending 表项，避免无效记录长期占用空间。

默认超时时间：

```text
5 秒
```

该功能对应课程资料中要求考虑的“超时处理”。

### 1.8 程序可读性与结构

项目已从单文件拆分为多个模块，便于阅读、修改和答辩解释。

源码结构：

```text
include\dnsrelay.h
src\main.c
src\server.c
src\dns_message.c
src\host_table.c
src\pending.c
src\util.c
```

各模块职责明确：

- `main.c`：命令行参数解析和程序入口。
- `server.c`：UDP socket、主循环、客户端查询处理、外部响应处理。
- `dns_message.c`：DNS 报文解析和响应构造。
- `host_table.c`：配置表读取和域名查找。
- `pending.c`：中继 ID 映射和超时清理。
- `util.c`：通用工具函数。
- `dnsrelay.h`：公共类型、常量和函数声明。

代码中关键逻辑已有中文注释，便于现场说明。

## 2. 编译与运行

### 2.1 编译

在项目根目录执行：

```powershell
mingw32-make clean
mingw32-make
```

编译成功后生成：

```text
dnsrelay.exe
```

等价的直接编译命令：

```powershell
gcc -Wall -Wextra -std=c11 -O2 -Iinclude -o dnsrelay.exe src/main.c src/server.c src/dns_message.c src/host_table.c src/pending.c src/util.c -lws2_32
```

### 2.2 运行

命令格式：

```powershell
.\dnsrelay.exe [-d | -dd] [dns-server-ipaddr] [filename]
```

常用运行方式：

```powershell
.\dnsrelay.exe -d 8.8.8.8 docs\reference\dnsrelay.txt
```

参数说明：

- `-d`：输出简要调试信息。
- `-dd`：输出更详细调试信息。
- `dns-server-ipaddr`：外部 DNS 服务器地址。
- `filename`：本地域名表文件。

## 3. 建议验收演示流程

### 3.1 编译演示

执行：

```powershell
mingw32-make clean
mingw32-make
```

说明项目可以从源码编译生成可执行文件。

### 3.2 启动程序

执行：

```powershell
.\dnsrelay.exe -d 8.8.8.8 docs\reference\dnsrelay.txt
```

启动成功后，程序会输出类似信息：

```text
dnsrelay started: listen=0.0.0.0:53 upstream=8.8.8.8 table=docs\reference\dnsrelay.txt entries=...
```

### 3.3 设置系统 DNS

将本机 DNS 服务器设置为：

```text
127.0.0.1
```

清空 DNS 缓存：

```powershell
ipconfig /flushdns
```

### 3.4 测试本地 A 记录应答

执行：

```powershell
nslookup test1 127.0.0.1
```

预期：

```text
Address: 11.111.11.111
```

说明程序成功根据本地域名表直接返回 IP 地址。

### 3.5 测试不良网站拦截

执行：

```powershell
nslookup test0 127.0.0.1
```

预期：

```text
域名不存在
```

说明程序成功将 `0.0.0.0` 表项转换为 DNS 名字错误响应。

### 3.6 测试外部 DNS 中继

执行：

```powershell
nslookup example.com 127.0.0.1
```

预期：

```text
返回 example.com 的外部 DNS 解析结果
```

说明程序在本地表未命中时，能够向外部 DNS 转发查询并返回响应。

### 3.7 观察调试输出

使用 `-d` 参数运行时，程序会输出查询域名、ID 转换、中继响应等调试信息。

可用于现场说明：

- 查询是否进入程序。
- 查询是否命中本地域名表。
- 未命中查询是否转发外部 DNS。
- 外部响应是否恢复原客户端 ID。

## 4. 建议重点讲解的代码位置

### 4.1 DNS 报文解析

文件：

```text
src\dns_message.c
```

重点函数：

```c
dns_parse_question
```

讲解要点：

- DNS QNAME 不是普通字符串。
- 每段域名 label 前有 1 字节长度。
- 域名以 0 长度 label 结束。
- 程序将其转换为常见的点分域名。

### 4.2 本地响应构造

文件：

```text
src\dns_message.c
```

重点函数：

```c
dns_build_a_response
dns_build_name_error
```

讲解要点：

- A 记录响应写入 Answer 区域。
- `c00c` 是 DNS 域名压缩指针，指向原查询域名。
- `0.0.0.0` 表项返回 `RCODE=3`，表示名字错误。

### 4.3 ID 转换

文件：

```text
src\server.c
src\pending.c
```

重点函数：

```c
forward_to_upstream
handle_upstream_response
pending_next_id
pending_find_by_id
```

讲解要点：

- 客户端 ID 不能直接作为中继 ID 使用。
- 程序生成 relay ID 并记录映射。
- 外部 DNS 响应回来后恢复客户端原始 ID。
- 这样可以支持多个客户端并发查询。

### 4.4 UDP 主循环

文件：

```text
src\server.c
```

重点函数：

```c
run_dns_relay
```

讲解要点：

- 使用 `select` 等待 socket 可读。
- 没有忙等待，CPU 占用低。
- 每轮循环都会清理超时 pending 请求。

### 4.5 配置表读取

文件：

```text
src\host_table.c
```

重点函数：

```c
load_host_table
find_host_entry
```

讲解要点：

- 每行读取 IP 和域名。
- IP 使用 `inet_pton` 转为 IPv4 二进制格式。
- 域名统一转小写后保存和匹配。

## 5. 老师可能提问的问题与回答要点

### 5.1 为什么监听 53 端口？

DNS 标准服务端口是 UDP 53。系统 DNS 客户端默认会向 DNS 服务器的 53 端口发送查询，所以本程序要作为系统 DNS 服务器使用时，需要监听 53 端口。

### 5.2 为什么使用 UDP？

课程资料和 RFC1035 中说明，标准 DNS 查询通常使用 UDP，服务器端口为 53。UDP 报文最大 DNS 载荷通常为 512 字节。

### 5.3 DNS Header 中 ID 有什么作用？

ID 用于匹配查询和响应。客户端发送查询时设置 ID，服务器响应时复制该 ID，客户端据此判断响应对应哪个查询。

### 5.4 为什么中继时要转换 ID？

多个客户端可能同时查询，且不同客户端可能使用相同 ID。如果直接转发原始 ID，外部 DNS 响应回来后可能无法判断该响应属于哪个客户端。程序通过 relay ID 和 pending 表解决这个问题。

### 5.5 `0.0.0.0` 为什么表示拦截？

这是课程设计约定。当本地域名表中某域名对应 `0.0.0.0` 时，不返回该地址，而是返回域名不存在错误，从而实现不良网站拦截。

### 5.6 QNAME 如何解析？

DNS 报文中的 QNAME 由多个 label 组成，每个 label 前有长度字节，最后以 0 字节结束。例如 `www.bupt.edu.cn` 在报文中按 `www`、`bupt`、`edu`、`cn` 四段保存。

### 5.7 `c00c` 是什么？

`c00c` 是 DNS 报文中的域名压缩指针。高两位 `11` 表示这是压缩指针，后 14 位是偏移量。`0x000c` 表示指向报文偏移 12 的原始 QNAME。

### 5.8 如何处理 UDP 丢包？

程序不会无限保存中继请求。每个 pending 表项记录发送时间，超过超时时间后自动清理。

### 5.9 程序是否支持所有 DNS 类型？

本地表直接回答只支持 A 类型、IN 类查询，符合本课程设计中“域名到 IP 地址”的核心要求。其他查询类型走外部 DNS 中继。

## 6. 当前项目材料清单

验收时建议准备以下文件：

```text
Makefile
README.md
dnsrelay.exe
include\dnsrelay.h
src\main.c
src\server.c
src\dns_message.c
src\host_table.c
src\pending.c
src\util.c
docs\project_document.md
docs\acceptance_summary.md
docs\reference\dnsrelay.txt
reports\report_draft.docx
```

其中：

- 源码用于现场查看和提问。
- `dnsrelay.exe` 用于运行演示。
- `docs\acceptance_summary.md` 用于快速说明完成度和验收流程。
- `docs\project_document.md` 用于详细说明项目结构和代码功能。
- `reports\report_draft.docx` 可作为课程设计报告基础版本。

## 7. 总体结论

本项目已实现课程设计要求的 DNS 中继服务器主要功能：

- DNS UDP 服务器。
- 本地域名表解析。
- 普通 IP 本地应答。
- `0.0.0.0` 域名拦截。
- 外部 DNS 中继。
- 多客户端并发场景下的 ID 转换。
- UDP 超时清理。
- 调试输出。
- 项目文档和报告草稿。

从课程设计功能要求、代码结构、现场演示和报告材料角度看，项目已具备验收条件。
