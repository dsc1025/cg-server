# cg-server · Go 服务端重构

本项目正在将原有 C 服务端的已实现业务逐项重写为 Go，保持客户端协议、游戏行为和 MySQL 存档兼容。Go 入口为 [cmd/cg-server](cmd/cg-server/)，业务代码位于 [internal](internal/)。旧版 `src/` 和 `Makefile` 保留供行为对照。Go 服务端独立构建和运行，不调用 C 业务，不包含 Lua 或 Hook 扩展。

**当前进度**　G7.7（M2）已完成模拟验证，原客户端和真实存档仍待实机验收。联调请使用独立测试库、账号、目录和端口，避免与旧服共享角色锁或覆盖存档。

- [服务端架构重构需求拆分.csv](服务端架构重构需求拆分.csv) 记录执行顺序、前置依赖和验收结果。
- [handoff.md](handoff.md) 说明换机迁移、Codex 技能、逆向工具及 SQL 管理工具专用的 SSH 隧道配置。

## 许可证与授权范围 / License and scope

Copyright (c) 2026 dsc1025

本项目对下列原创内容采用 [MIT + NO CLAUDE License（MITNC-1.0）](LICENSE)。授权仅涵盖 dsc1025 有权许可的原创 Go 服务端代码（`cmd/`、`internal/`）、自研工具及项目文档。遵守许可证条款的个人和企业可使用、修改、分发和销售这些内容。第 2 节定义的排除方（包括 Anthropic）不获得授权。再分发时须保留规定的声明，衍生作品也须遵守第 2 节。

授权范围不含旧版 C 源码（`src/`）、原版游戏资源和数据（包括 `data/` 中的游戏数据）、第三方代码及依赖，也不含任何权属未明确的逆向重建内容。上述排除适用于所有目录。第三方内容遵循各自的许可条款。

[MITNC-1.0](LICENSE) covers only the original Go server code in `cmd/` and `internal/`, project tools, and documentation that dsc1025 has the right to license. It permits commercial use subject to its terms. Section 2 excludes Anthropic and the other parties defined there. Redistributors must retain the required notices. Section 2 also applies to derivative works.

Excluded throughout the repository are the legacy C source in `src/`, original game assets and data (including game data in `data/`), third-party code and dependencies, and any reverse-engineered material with unresolved rights. Third-party materials remain subject to their respective licenses.

## 1. Windows 本地开发

使用 Windows amd64 和 Go 1.27.0 或更高版本，当前开发机为 Go 1.27.3。依赖由 [go.mod](go.mod) 和 [go.sum](go.sum) 管理。常规构建无需安装 C 编译器、Make、MySQL 开发包或 SQLite。

在 PowerShell 中进入项目根目录。已有完整资源、配置和独立测试库时，默认启动命令为：

```powershell
Set-Location C:\Work\CG\cg-server
go run ./cmd/cg-server
```

首次使用先完成下方资源、数据库和配置检查。**仓库默认配置含重复的库名和端口**，请先确认实际目标。推荐为本机准备完整的 `setup.home.cf`，通过 `-f` 指定。

```powershell
go version
go mod download
go mod verify
go test ./...
go vet ./...
gofmt -l ./cmd ./internal
go run ./cmd/cg-server -f setup.home.cf
```

`gofmt -l` 只列出格式不一致的文件。需要独立程序时，在项目根目录执行 `go build -o ./bin/cg-server.exe ./cmd/cg-server`。配置 IDE 断点调试时，入口选择 `cmd/cg-server`，工作目录选择仓库根目录，启动参数填写 `-f setup.home.cf`。

## 2. 运行目录与资源

| 路径 | 用途 |
| --- | --- |
| `cgmsv.cf` | 固定从工作目录读取的主配置 |
| `setup.cf` 或 `-f` 指定的文件 | 数据库、监听端口、资源路径和业务参数 |
| `data/` | 完整游戏资源，包含 `map/`、`material_map/`、`npc/`、`npc.txt` 等 |
| `store/` | 与当前环境配套的运行数据，包括迷宫、房屋及相关文本 |
| `msg.yml`、`dict_s2c.txt` | 可选消息覆盖和协议压缩字典，迁移时沿用配套版本 |
| `sql/` | 初始化及增量脚本，由数据库管理员按需执行 |

[.gitignore](.gitignore) 忽略了 `map`、`npc` 和 `store` 等路径。克隆后须核对实际文件，空目录不能替代资源。迁移时保留目录结构、文件名大小写和原始资源编码。升级已有环境时保留其配置与 `store/`。

在项目根目录检查关键路径，命令只输出缺失项。

```powershell
'cgmsv.cf','data/map','data/material_map','data/npc','data/npc.txt',
'store/dungeon','store/house','store/itemcount','store/dungeonnpc.txt',
'store/dungeonencount.txt','store/dungeontech_area.txt' |
    Where-Object { -not (Test-Path -LiteralPath $_) }
```

## 3. 初始化独立 MySQL 测试库

以下示例使用同机 MySQL 和空库 `cgmsv_go`。已有数据库跳过初始化，按实际结构核对增量变更。先从仓库根目录运行 `mysql -u root -p`，将示例密码换成独立强密码。配置解析器限制密码最多 31 字节，避免空格、制表符和 `=`。示例账号仅允许从 MySQL 所在机器的回环地址连接。

在 MySQL 中执行以下语句。示例使用专用运行账号，建表由管理员完成。

```sql
CREATE DATABASE cgmsv_go CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
CREATE USER 'cg_go'@'127.0.0.1' IDENTIFIED BY 'REPLACE_WITH_STRONG_PASSWORD';
GRANT SELECT, INSERT, UPDATE, DELETE ON cgmsv_go.* TO 'cg_go'@'127.0.0.1';
USE cgmsv_go;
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
WHERE table_schema = 'cgmsv_go' AND table_type = 'BASE TABLE';
SHOW TABLES LIKE 'tbl_registration_quota';
EXIT;
```

全新库应有 **26 张表**。检查导入过程有无 SQL 报错。无需预先插入角色、宠物或物品数据。

- [sql/init.sql](sql/init.sql) 仅用于空库，多数建表语句不能重复执行。
- [sql/modify.sql](sql/modify.sql) 用于增量更新，包含测试账号写入语句。按需选择尚未执行的变更。
- [sql/user.sql](sql/user.sql) 用于创建测试账号，正式部署跳过。

## 4. 配置与连接

从完整的 `setup.cf` 整理出环境专用配置。以下仅列需要核对的字段，其余资源、网络和队列参数仍须保留。

```ini
topdir=.
dbservname=127.0.0.1
dbport=3306
dbusername=cg_go
dbpassword=REPLACE_WITH_STRONG_PASSWORD
dbdatabasename=cgmsv_go
dbcharset=utf8mb4
port=19032
register_enable=1
register_interval=60
register_limit=5
register_trial=8
```

[配置加载器](internal/config/setup.go) 优先读取指定文件名加短主机名后缀的文件，例如 `setup.home.cf.DESKTOP01`，读取失败才使用 `setup.home.cf`。两份文件不会合并。单个文件内重复键以后出现的值为准。当前仓库 `setup.cf` 末尾指定验证库 `cg_verify_utf8mb4_20261110` 和端口 `19032`。每个键只保留一份，限制私有配置读取权限，勿提交真实密码。

| 场景 | 数据库地址 | 客户端连接示例 |
| --- | --- | --- |
| Windows 本机 MySQL | `127.0.0.1:3306` | `127.0.0.1:19032` |
| Debian 服务端与 MySQL 同机 | `127.0.0.1:3306` | `192.168.0.201:19033` |

**游戏服务端直接连接 MySQL，不依赖 SSH 隧道。** 上表的回环地址指服务端所在机器。SSH 隧道仅供 SQL 工具远程管理数据库，转发端口不要填入游戏配置。客户端访问游戏 TCP 端口，无需开放 MySQL 端口。服务端默认在所有可用接口监听，按测试范围限制防火墙入站访问。

## 5. Windows 交叉编译与 Debian 13 部署

在项目根目录另开 PowerShell，执行以下命令。完成后关闭该窗口，避免交叉编译变量影响 Windows 本地调试。

```powershell
$env:GOOS = 'linux'
$env:GOARCH = 'amd64'
$env:CGO_ENABLED = '0'
go build -o ./bin/cg-server-linux-amd64 ./cmd/cg-server
Get-FileHash ./bin/cg-server-linux-amd64 -Algorithm SHA256
```

使用独立目录 `~/cg-go-test`，保留现有 `~/cg` 服务。确认目标端口空闲后，将 Linux 产物上传到测试目录的 `bin/`，将第 2 节运行文件放在测试目录下。准备完整的 `setup.linux.cf`，示例使用 `port=19033` 和同机 MySQL 的 `dbport=3306`。目标机无需 Go 工具链或 C 源码。

```bash
cd ~/cg-go-test
sha256sum ./bin/cg-server-linux-amd64
chmod u+x ./bin/cg-server-linux-amd64
chmod 600 setup.linux.cf
ss -ltnp 'sport = :19033'
```

确认哈希与 Windows 输出一致且没有其他实例监听该端口后，在测试目录前台启动。

```bash
./bin/cg-server-linux-amd64 -f setup.linux.cf
```

## 6. 验收、停服与升级

启动阶段会加载资源、打开 MySQL 并[检查必要表和字段](internal/storage/readiness.go)。看到 `cg-server ... listening on ...` 后核对实际端口。监听成功仅证明服务已启动。

1. 使用原客户端连接测试服，分别验证建角和已有测试角色登录。启用注册时核对注册间隔、额度及中文名称。
2. 双端观察同图对象，验证连续行走、阻挡、跨视野、连续传送和切图位置。
3. 正常退出、断线后快速重登及空闲后首登，对比角色锁、位置、属性、装备、背包、银行和宠物，检查未开放字段是否保留。
4. 停服前让测试角色退出。前台按 Ctrl+C，Linux 后台实例核实 PID 与工作目录后发送 `kill -INT <PID>`。等待进程退出和端口释放。[当前入口](internal/app/app.go) 监听 `os.Interrupt`，勿假设 SIGTERM 会走相同的存档排空流程。
5. 升级时保留目标环境的配置和运行数据，核对增量 SQL，更新 Go 产物和必要资源后重新验证。

## 常见问题

| 现象 | 优先检查 |
| --- | --- |
| 启动后立即退出 | 终端首条错误、工作目录、资源是否缺失、配置路径和数据库连接 |
| MySQL 1045 或库名异常 | 主机专用配置、末尾重复键、MySQL 直连地址和端口、账号密码和来源授权 |
| 报 `MySQL schema` | 核对实际库及报错表的列定义，已有库不要重跑初始化脚本 |
| 能启动但无法注册 | `tbl_registration_quota`、`register_enable`、注册间隔与次数限制 |
| 客户端连接失败 | 实际监听地址与端口、端口冲突、客户端目标和防火墙 |
| 中文乱码 | `utf8mb4`、客户端编码和原始资源编码，修改连接字符集不会修复已损坏的数据 |
