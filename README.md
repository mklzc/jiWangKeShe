# DNS 中继服务器课程设计

本项目实现课程资料要求的 DNS 中继服务器。程序读取 `IP 域名` 对照表，支持本地 A 记录应答、`0.0.0.0` 域名拦截、外部 DNS 中继和多客户端并发场景下的 DNS ID 转换。

详细项目结构、源码说明、运行流程和测试方法见：

- [docs/project_document.md](docs/project_document.md)
- [docs/acceptance_summary.md](docs/acceptance_summary.md)

## 编译

在 Windows + MinGW 环境执行：

```bash
mingw32-make
```

也可以直接执行：

```bash
gcc -Wall -Wextra -std=c11 -O2 -Iinclude -o dnsrelay.exe src/main.c src/server.c src/dns_message.c src/host_table.c src/pending.c src/util.c -lws2_32
```

## 运行

命令格式与课程资料中的参考实现保持一致：

```bash
dnsrelay [-d | -dd] [dns-server-ipaddr] [filename]
```

示例：

```bash
dnsrelay -d 202.106.0.20 docs\reference\dnsrelay.txt
```

如果不传参数，默认使用：

- 外部 DNS 服务器：`202.106.0.20`
- 配置文件：`docs\reference\dnsrelay.txt`

由于程序监听 UDP 53 端口，通常需要用管理员权限运行。

## 测试

1. 记下原 DNS 服务器地址：

```bash
ipconfig /all
```

2. 将系统 DNS 服务器设置为 `127.0.0.1`。

3. 运行本程序。

4. 使用以下命令测试：

```bash
nslookup bupt
nslookup test1
nslookup test0
nslookup www.bupt.edu.cn
ipconfig /flushdns
ipconfig /displaydns
```

其中：

- `test0` 在参考表中对应 `0.0.0.0`，应返回域名不存在。
- `test1`、`test2`、`sina`、`sohu`、`bupt` 可用于测试本地直接回答。
- 表中没有的域名会转发到外部 DNS。

## 代码结构概览

- `include/dnsrelay.h`：公共类型、常量和函数声明。
- `src/main.c`：命令行参数解析和程序入口。
- `src/server.c`：UDP socket、主循环、客户端查询和中继响应处理。
- `src/dns_message.c`：DNS Question 解析和响应报文构造。
- `src/host_table.c`：配置表读取与域名查找。
- `src/pending.c`：中继 ID 映射和超时清理。
- `src/util.c`：字节序读写、字符串处理和调试输出。
- `docs/reference/dnsrelay.txt`：课程资料提供的 IP-域名对照表。

程序主体由以下部分组成：

- 配置表读取与域名查找。
- DNS Question 解析。
- 本地 A 记录响应与 NXDOMAIN 响应构造。
- 中继请求 ID 转换与超时清理。
- 单 socket 的 UDP `select` 事件循环。
