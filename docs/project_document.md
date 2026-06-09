# DNS 中继服务器项目文档

## 1. 项目概述

本项目实现计算机网络课程设计要求的 DNS 中继服务器。程序运行后监听本机 UDP 53 端口，接收客户端 DNS 查询请求，并根据本地域名表或外部 DNS 服务器返回查询结果。

项目严格围绕课程资料中的“DNS 中继服务器”题目实现，核心功能包括：

- 读取 `IP 地址-域名` 对照表。
- 域名命中本地表且 IP 为普通 IPv4 地址时，直接返回 A 记录。
- 域名命中本地表且 IP 为 `0.0.0.0` 时，返回“域名不存在”错误，用于不良网站拦截。
- 域名未命中本地表时，转发到外部 DNS 服务器，再把外部响应返回给客户端。
- 支持多个客户端并发查询时的 DNS 报文 ID 转换。
- 定期清理超时的中继请求，避免 UDP 丢包导致状态表长期占用。

## 2. 开发与运行环境

推荐环境：

- 操作系统：Windows
- 编译器：MinGW GCC
- 编程语言：C
- 网络库：Winsock2
- 构建工具：`mingw32-make`

本项目使用 UDP Socket。正式运行时监听 DNS 标准端口 53，该端口通常需要管理员权限。

## 3. 项目目录结构

```text
.
|-- Makefile
|-- README.md
|-- dnsrelay.exe
|-- include
|   `-- dnsrelay.h
|-- src
|   |-- main.c
|   |-- server.c
|   |-- dns_message.c
|   |-- host_table.c
|   |-- pending.c
|   `-- util.c
|-- docs
|   |-- project_document.md
|   |-- course_design_dns.pptx
|   `-- reference
|       |-- dnsrelay.txt
|       |-- dnsrelay_reference.exe
|       |-- dns_chapter_14.pdf
|       |-- rfc1034.txt
|       |-- rfc1035.txt
|       |-- rfc1035.pdf
|       `-- rfc1035.doc
`-- reports
    |-- report_draft.md
    `-- report_draft.docx
```

## 4. 各目录说明

### 4.1 `include`

保存公共头文件。

- `include/dnsrelay.h`

  定义项目中共用的常量、类型和函数声明，包括 DNS 端口、报文长度、DNS 类型值、域名表结构、中继请求结构等。

### 4.2 `src`

保存 C 源码文件。代码按功能拆分，避免所有逻辑集中在单个文件中。

### 4.3 `docs`

保存项目文档和课程资料。

- `docs/project_document.md`：本项目详细说明文档。
- `docs/course_design_dns.pptx`：课程设计 PPT。
- `docs/reference`：课程提供的 RFC、教材章节、参考程序和域名表。

### 4.4 `reports`

保存课程设计报告草稿。

- `reports/report_draft.md`：Markdown 版本报告草稿。
- `reports/report_draft.docx`：Word 版本报告草稿。

## 5. 代码文件功能说明

### 5.1 `include/dnsrelay.h`

该文件是全项目公共接口，主要内容包括：

- Windows Socket 相关头文件包含。
- DNS 常量定义：
  - `DNS_PORT`：本机监听端口，默认 53。
  - `DNS_UPSTREAM_PORT`：外部 DNS 服务器端口，固定 53。
  - `DNS_MAX_PACKET`：UDP DNS 报文最大长度，按 RFC1035 使用 512 字节。
  - `DNS_TYPE_A`：A 记录类型值，等于 1。
  - `DNS_CLASS_IN`：Internet 类，等于 1。
- 默认参数：
  - 默认外部 DNS 服务器：`202.106.0.20`
  - 默认配置文件：`docs\reference\dnsrelay.txt`
- 数据结构：
  - `HostEntry`：一条域名和 IPv4 地址映射。
  - `HostTable`：本地域名表。
  - `PendingQuery`：一个等待外部 DNS 响应的中继请求。
  - `Question`：从 DNS Question 中解析出的查询信息。
- 各模块函数声明。

### 5.2 `src/main.c`

负责命令行参数解析和程序入口。

支持的命令格式为：

```bash
dnsrelay [-d | -dd] [dns-server-ipaddr] [filename]
```

其中：

- `-d`：输出简要调试信息。
- `-dd`：输出更详细调试信息。
- `dns-server-ipaddr`：指定外部 DNS 服务器地址。
- `filename`：指定 IP-域名对照表文件。

解析完成后，`main` 调用 `run_dns_relay` 启动服务器。

### 5.3 `src/server.c`

负责服务器核心逻辑，是项目的运行主干。

主要函数：

- `init_socket`

  创建 UDP socket，绑定本机 `DNS_PORT`，并初始化外部 DNS 服务器地址。

- `same_endpoint`

  判断收到的数据包是否来自外部 DNS 服务器。来自外部 DNS 的包按中继响应处理，其他包按客户端查询处理。

- `handle_upstream_response`

  处理外部 DNS 响应。程序根据响应中的 relay ID 查找 pending 表，将报文 ID 改回客户端原始 ID，然后发送给原客户端。

- `forward_to_upstream`

  处理本地表未命中的查询。程序为该请求生成新的 relay ID，保存客户端地址和原始 ID，再把查询转发给外部 DNS 服务器。

- `answer_from_table`

  处理本地表命中的查询。如果 IP 为 `0.0.0.0`，返回名字错误；否则返回 A 记录。

- `handle_client_query`

  处理客户端 DNS 查询。该函数先解析 Question，再查本地域名表，最后选择本地回答或外部中继。

- `run_dns_relay`

  初始化 Winsock、读取配置表、创建 socket，并进入 `select` 主循环。

### 5.4 `src/dns_message.c`

负责 DNS 报文解析和构造。

主要函数：

- `dns_parse_question`

  解析 DNS 查询报文中的 Question 部分。该函数按照 RFC1035 的 QNAME 格式读取域名标签，并解析 QTYPE 和 QCLASS。

- `dns_build_name_error`

  构造“域名不存在”响应。用于本地表中 IP 为 `0.0.0.0` 的域名。响应码 RCODE 设置为 3。

- `dns_build_a_response`

  构造 A 记录响应。Answer 区域包含：

  - NAME：使用 `c00c` 压缩指针指向原查询域名。
  - TYPE：A。
  - CLASS：IN。
  - TTL：60 秒。
  - RDLENGTH：4。
  - RDATA：IPv4 地址。

### 5.5 `src/host_table.c`

负责读取和查询本地域名表。

主要函数：

- `load_host_table`

  从配置文件中读取域名映射。文件每行格式为：

  ```text
  IP地址 域名
  ```

  例如：

  ```text
  11.111.11.111 test1
  0.0.0.0 test0
  ```

- `find_host_entry`

  根据域名查找本地表项。读取和查询时都将域名转为小写，因此匹配不受大小写影响。

### 5.6 `src/pending.c`

负责维护中继请求状态表。

DNS 使用 UDP 传输，多个客户端可能同时发起查询。程序转发查询到外部 DNS 时，不能直接依赖客户端原始 ID，否则不同客户端可能出现 ID 冲突。因此项目使用 pending 表保存 ID 映射关系。

主要函数：

- `pending_find_by_id`

  根据 relay ID 查找未完成请求。

- `pending_alloc`

  分配一个空闲 pending 表项。

- `pending_cleanup`

  清理超时请求。外部 DNS 可能因为 UDP 丢包不返回响应，因此需要定期删除过期记录。

- `pending_next_id`

  生成一个当前 pending 表中未使用的 relay ID。

### 5.7 `src/util.c`

保存通用辅助函数。

主要功能：

- 调试输出控制。
- 读写 DNS 报文中的 16 位和 32 位大端整数。
- 字符串转小写。
- 删除配置文件行首和行尾空白字符。

## 6. 程序运行流程

### 6.1 启动流程

```text
main
  -> 解析命令行参数
  -> run_dns_relay
      -> 初始化 Winsock
      -> 读取 docs\reference\dnsrelay.txt
      -> 创建并绑定 UDP socket
      -> 进入 select 主循环
```

### 6.2 客户端查询处理流程

```text
收到 UDP 报文
  -> 判断来源不是外部 DNS
  -> 解析 DNS Question
  -> 查询本地域名表
      -> 命中普通 IP：构造 A 响应并返回
      -> 命中 0.0.0.0：构造名字错误响应并返回
      -> 未命中：替换 ID，记录 pending，转发外部 DNS
```

### 6.3 外部 DNS 响应处理流程

```text
收到 UDP 报文
  -> 判断来源是外部 DNS
  -> 读取 relay ID
  -> 查询 pending 表
  -> 恢复客户端原始 ID
  -> 响应转发给原客户端
  -> 删除 pending 表项
```

## 7. 编译项目

在项目根目录执行：

```bash
mingw32-make
```

等价的直接编译命令为：

```bash
gcc -Wall -Wextra -std=c11 -O2 -Iinclude -o dnsrelay.exe src/main.c src/server.c src/dns_message.c src/host_table.c src/pending.c src/util.c -lws2_32
```

清理编译产物：

```bash
mingw32-make clean
```

## 8. 运行项目

### 8.1 默认运行

```bash
dnsrelay
```

默认参数为：

- 外部 DNS 服务器：`202.106.0.20`
- 域名表文件：`docs\reference\dnsrelay.txt`

### 8.2 输出调试信息

```bash
dnsrelay -d
```

或：

```bash
dnsrelay -dd
```

### 8.3 指定外部 DNS 和域名表

```bash
dnsrelay -d 8.8.8.8 docs\reference\dnsrelay.txt
```

## 9. 系统 DNS 设置与测试

正式测试时，需要让客户端把 DNS 查询发给本程序。

操作步骤：

1. 使用管理员权限启动命令行。
2. 运行 `dnsrelay.exe`。
3. 将系统 DNS 服务器设置为 `127.0.0.1`。
4. 清空系统 DNS 缓存。
5. 使用 `nslookup` 测试。

常用命令：

```bash
ipconfig /all
ipconfig /flushdns
ipconfig /displaydns
nslookup test1
nslookup test0
nslookup example.com
```

测试预期：

- `test1`：本地表中为 `11.111.11.111`，应返回该地址。
- `test0`：本地表中为 `0.0.0.0`，应返回域名不存在。
- `example.com`：本地表中不存在，应转发到外部 DNS。

## 10. 注意事项

1. 监听 UDP 53 端口通常需要管理员权限。
2. 如果 53 端口已被其他 DNS 服务占用，程序会绑定失败。
3. UDP 不保证可靠传输，因此外部 DNS 请求可能超时。
4. 本项目本地直接回答只处理 A 类型、IN 类查询；其他类型会走外部中继。
5. 修改 `docs\reference\dnsrelay.txt` 后，需要重启程序才能重新加载配置。

## 11. 调试端口说明

正式程序默认监听 53 端口。为了在普通权限下测试，可以临时编译为其他端口，例如 5300：

```bash
gcc -Wall -Wextra -std=c11 -O2 -Iinclude -DDNS_PORT=5300 -o dnsrelay_test.exe src/main.c src/server.c src/dns_message.c src/host_table.c src/pending.c src/util.c -lws2_32
```

这只改变本机监听端口，外部 DNS 服务器仍然使用标准 53 端口。

## 12. 可维护性说明

项目目前按职责拆分为多个小文件：

- 修改命令行参数：看 `src/main.c`。
- 修改 socket 主循环：看 `src/server.c`。
- 修改 DNS 报文格式处理：看 `src/dns_message.c`。
- 修改配置表格式：看 `src/host_table.c`。
- 修改 ID 映射和超时策略：看 `src/pending.c`。
- 修改通用工具函数：看 `src/util.c`。

这种结构便于验收时解释代码，也便于后续扩展功能。
