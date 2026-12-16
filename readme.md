# cg-server 编译与部署

以下以 Debian / Ubuntu、同机 MySQL、部署目录 `~/server` 和游戏端口 `19032/TCP` 为例。除安装软件和管理 MySQL 外，使用运行服务的普通用户执行命令。

## 1. 安装依赖

```bash
sudo apt update
sudo apt install build-essential pkg-config default-libmysqlclient-dev libsqlite3-dev liblz4-dev libyaml-dev default-mysql-client
pkg-config --cflags --libs mysqlclient
```

编译需要支持 C11 的编译器、GNU Make 和能找到 `mysqlclient` 的 pkg-config。Makefile 还链接 SQLite3、LZ4、LibYAML、pthread 和数学库。即使运行时使用 MySQL，也要安装 SQLite3 开发包。上述系统的 glibc 提供 iconv。

以上命令只安装编译依赖和数据库客户端。若在 Ubuntu 上新建本机 MySQL 服务，可执行以下命令。使用已有数据库服务器时跳过此步。

```bash
sudo apt install mysql-server
sudo systemctl enable --now mysql
sudo systemctl is-active mysql
```

## 2. 准备部署目录

将下列文件和目录上传到运行用户的 `~/server/`，保留目录结构、文件名大小写和原始资源编码。

| 路径 | 用途 |
| --- | --- |
| `Makefile`、`src/` | 编译所需的全部 C 源码和头文件 |
| `setup.cf`、`cgmsv.cf` | 服务配置和资源路径 |
| `data/` | 完整游戏资源，包括 `map/`、`material_map/`、`npc/` 及各数据文件 |
| `store/` | 与当前版本配套的初始文件及可写运行数据 |
| `sql/` | 新库初始化及已有数据库升级脚本 |
| `msg.yml`、`dict_s2c.txt` | 可选的消息覆盖文件和协议压缩字典。迁移已有环境时沿用原配置 |

**只克隆 Git 仓库无法获得完整资源。** 当前 `.gitignore` 忽略了 `map`、`npc` 和 `store`。新服需另行上传完整资源和干净的初始 `store/`。升级时保留目标服务器的 `store/`，不要用其他服务器的运行数据覆盖它。

```bash
cd ~/server
mkdir -p log store/dungeon store/house store/itemcount
ls -ld data/map data/material_map data/npc store log
ls -l setup.cf cgmsv.cf data/npc.txt store/dungeonnpc.txt store/dungeonencount.txt store/dungeontech_area.txt
```

确保运行用户可以读取配置和资源、写入 `store/`、`log/` 和部署目录。创建空目录无法补齐缺少的资源文件。

## 3. 编译

```bash
cd ~/server
make
ls -l bin/cg-server
```

编译产物为 `bin/cg-server`。Makefile 自动收集 `src/*.c` 和 `src/*.h`。更新代码时也要同步新增的源文件和头文件。

## 4. 初始化全新 MySQL 数据库

以下命令假设本机使用 `sudo mysql` 管理数据库。若使用密码认证，可将其换成 `mysql -u root -p`。先把示例密码替换成独立的强密码，再执行。受 `setup.cf` 解析规则限制，密码最多 31 字节，不能含空格、制表符或 `=`。

```bash
cd ~/server
sudo mysql
```

在 MySQL 中执行以下语句。示例使用专用运行账号，建表由管理员完成。

```sql
CREATE DATABASE cgmsv CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
CREATE USER 'cg_server'@'127.0.0.1' IDENTIFIED BY '替换为实际强密码';
GRANT SELECT, INSERT, UPDATE, DELETE ON cgmsv.* TO 'cg_server'@'127.0.0.1';
USE cgmsv;
SOURCE sql/init.sql;
```

**当前 `init.sql` 创建 25 张表，尚缺注册限额表。** 继续在同一 MySQL 会话中执行以下建表语句，内容取自 [sql/modify.sql](sql/modify.sql)。当前配置启用了注册，注册额度查询和提交都依赖此表。

```sql
CREATE TABLE IF NOT EXISTS `tbl_registration_quota` (
  `source_ip` varchar(45) CHARACTER SET ascii NOT NULL,
  `last_success` bigint NOT NULL DEFAULT 0,
  `daily_count` int NOT NULL DEFAULT 0,
  PRIMARY KEY (`source_ip`)
) ENGINE=InnoDB;

SELECT COUNT(*) AS table_count
FROM information_schema.tables
WHERE table_schema = 'cgmsv' AND table_type = 'BASE TABLE';
SHOW TABLES LIKE 'tbl_registration_quota';
EXIT;
```

全新库应有 **26 张表**。检查导入过程有无 SQL 报错。无需预先插入角色、宠物或物品数据。

- [sql/init.sql](sql/init.sql) 仅用于空库，多数建表语句不能重复执行。
- [sql/modify.sql](sql/modify.sql) 用于增量更新，包含测试账号写入语句。按需选择尚未执行的变更。
- [sql/user.sql](sql/user.sql) 用于创建测试账号，正式部署跳过。

## 5. 配置服务

编辑服务器上的 `~/server/setup.cf`，保留其余资源和业务配置。**同名配置以后出现的值为准。** 当前仓库文件末尾还指定了验证库 `cg_verify_utf8mb4_20261110` 和端口 `19032`。请将重复项合并，每个键只保留一行，避免连错数据库。

```ini
topdir=.
dbservname=127.0.0.1
dbport=3306
dbusername=cg_server
dbpassword=替换为实际强密码
dbdatabasename=cgmsv
dbcharset=utf8mb4
port=19032
register_enable=1
register_interval=60
register_limit=5
register_trial=8
```

密码须与 MySQL 账号一致。限制配置文件读取权限，不要将部署密码提交到仓库。

```bash
cd ~/server
chmod 600 setup.cf
grep -nE '^(dbservname|dbport|dbusername|dbdatabasename|dbcharset|port|register_enable)=' setup.cf
mysql -h 127.0.0.1 -P 3306 -u cg_server -p --default-character-set=utf8mb4 cgmsv -e 'SHOW TABLES;'
```

若使用远程 MySQL，请同步调整账号允许连接的来源地址、数据库主机和连接验证命令。客户端连接游戏服务器的 TCP 端口，按需在防火墙和云安全组放行游戏端口。客户端无需访问 MySQL 端口。

## 6. 启动与验证

从部署目录启动，程序会相对当前工作目录读取 `cgmsv.cf`、`setup.cf` 和资源文件。启动前先确认端口未被其他实例占用。

```bash
cd ~/server
ss -ltnp 'sport = :19032'
CG_LOGIN_TRACE=1 nohup ./bin/cg-server >>nohup.out 2>&1 </dev/null &
echo $!
tail -f nohup.out
```

记录输出的进程号。看到 `Listening on port 19032; created ... NPCs.` 后，按 Ctrl+C 退出日志跟踪，再执行以下命令。

```bash
ss -ltnp 'sport = :19032'
tail -n 50 nohup.out
```

确认监听进程为 `cg-server`。使用匹配的 UTF-8 客户端连接，依次验证注册、登录、创建简繁体混合名称的角色、进入地图、聊天、NPC 对话和退出重登。确认角色名、位置和物品保存正常。排查结束后，下次启动可省略 `CG_LOGIN_TRACE=1`。

## 7. 停服与升级

1. 提前通知玩家下线。使用 `ss -ltnp 'sport = :19032'` 确认目标 PID，通过 `readlink /proc/<PID>/cwd` 核对实例目录，将 `<PID>` 替换为实际数字。
2. 执行 `kill -TERM <PID>` 请求正常停服，等待进程退出、端口释放。
3. 上传修改过的源码、头文件和必要资源。保留服务器配置与运行数据，按版本核对增量 SQL。已有库不要重跑 `init.sql`。
4. 回到 `~/server` 执行 `make`，编译成功后按第 6 节启动并验证。

## 常见问题

| 现象 | 优先检查 |
| --- | --- |
| 找不到 `mysql.h` 或无法链接 MySQL | 检查开发包和 `pkg-config --cflags --libs mysqlclient` 的输出 |
| 启动后立即退出 | 检查 `nohup.out`、工作目录、配置文件、资源完整性、目录权限和 MySQL 连接 |
| 能启动但不能注册 | 核对实际连接的库、`tbl_registration_quota`、`register_enable`、注册间隔和次数限制 |
| 登录后看不到原角色 | 核对 `setup.cf` 末尾的数据库名及重复配置 |
| 中文乱码或客户端报告 UTF-8 错误 | 核对 `dbcharset=utf8mb4`、客户端版本和原始资源编码。修改连接字符集无法自动修复已经损坏的数据 |
