# cg-server

## 运行环境

| 环境 | 要求 |
| --- | --- |
| Windows 本地运行及构建 | Windows amd64、PowerShell、Go 1.27.0 或更高版本 |
| Linux 部署 | Debian 13 amd64。使用交叉编译产物时，目标机无需安装 Go |
| 数据库 | MySQL，字符集 `utf8mb4`，每个运行实例使用独立数据库 |

服务端入口为 [cmd/cg-server](cmd/cg-server/)。从运行目录启动，确保以下文件和目录就位。

| 路径 | 用途 |
| --- | --- |
| `cgmsv.cf` | 主配置，固定从工作目录读取 |
| `setup.cf` | 默认服务配置，可通过 `-f` 指定其他完整配置文件 |
| `data/` | 地图、NPC、事件脚本等资源，检查 `map/`、`material_map/`、`npc/` 和 `npc.txt` |
| `store/` | 迷宫、房屋地图等运行数据，按服务配置准备 |
| `house/` | 独立住宅契约，须允许服务账号读写 |
| `msg.yml`、`dict_s2c.txt` | 可选的消息覆盖文件和协议压缩字典 |

[.gitignore](.gitignore) 排除了部分资源和运行数据。首次部署需另行准备完整文件，保留原始编码和文件名大小写。升级时保留目标环境的配置、`store/` 和 `house/`。

## MySQL 初始化

**仅在新建空库时执行。** 从项目根目录用 `mysql -u root -p` 登录 MySQL，先替换示例密码。[sql/init.sql](sql/init.sql) 首行指定 `USE cgmsv_go;`，使用其他库名时须先核对脚本目标。

```sql
CREATE DATABASE cgmsv_go CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
USE cgmsv_go;
SOURCE sql/init.sql;
CREATE USER 'cg_go'@'127.0.0.1' IDENTIFIED BY 'REPLACE_WITH_STRONG_PASSWORD';
GRANT SELECT, INSERT, UPDATE, DELETE ON cgmsv_go.* TO 'cg_go'@'127.0.0.1';
SHOW TABLES;
```

初始化脚本已包含注册限额表 `tbl_registration_quota`。已有库按需执行 [sql/modify.sql](sql/modify.sql) 中尚未应用的结构变更。该文件含测试账号写入语句，正式环境请跳过测试数据和 `sql/user.sql`。

## 服务配置

以完整的 `setup.cf` 为基础配置各环境。以下仅列关键字段，保留其余参数和资源路径。密码最多 31 字节，避免空格、制表符和 `=`。真实凭据留在部署环境。

```ini
topdir=.
gameservname=cgmsv
port=19032
dbservname=127.0.0.1
dbport=3306
dbusername=cg_go
dbpassword=REPLACE_WITH_STRONG_PASSWORD
dbdatabasename=cgmsv_go
dbcharset=utf8mb4
```

程序优先读取带短主机名后缀的配置，例如 `setup.cf.DESKTOP01`，读取失败才使用 `setup.cf`。`-f` 指定的文件也遵循此规则。配置文件不会合并，重复键以最后一次为准。启动前核对文件末尾的库名和端口。

**测试服与正式服请分库运行。** 启动时服务端会取得数据库独占运行权并回收残留在线锁。客户端连接游戏端口，MySQL 端口只需对服务端可达。

## Windows 本地运行

在项目根目录打开 PowerShell，确认默认配置指向本地测试环境后执行：

```powershell
go mod download
go run ./cmd/cg-server
```

使用独立配置时运行 `go run ./cmd/cg-server -f setup.home.cf`。本地客户端连接 `127.0.0.1:19032`。

如需从 Windows 访问 Debian 上的独立测试库，可另开 PowerShell 窗口建立 SSH 隧道并保持运行：

```powershell
ssh -N -L 127.0.0.1:13306:127.0.0.1:3306 cg@local
```

将 `cg@local` 换成实际 SSH 目标。Windows 服务配置使用 `dbservname=127.0.0.1`、`dbport=13306`。Debian 服务端与 MySQL 同机时直接使用 `127.0.0.1:3306`。

## Debian 13 部署

### 1. 在 Windows 构建 Linux 产物

在项目根目录另开 PowerShell 窗口，构建后关闭该窗口，避免环境变量影响本地运行。

```powershell
$env:GOOS = 'linux'
$env:GOARCH = 'amd64'
$env:CGO_ENABLED = '0'
go build -o ./bin/cg-server-linux-amd64 ./cmd/cg-server
Get-FileHash ./bin/cg-server-linux-amd64 -Algorithm SHA256
```

### 2. 上传并启动

以独立目录 `~/cg-go-test` 为例。将产物上传至该目录的 `bin/`，在运行目录准备主配置、资源和运行数据。准备完整的 `setup.linux.cf`，示例使用 `port=19032` 和同机 MySQL 的 `dbport=3306`。

```bash
cd ~/cg-go-test
sha256sum ./bin/cg-server-linux-amd64
chmod u+x ./bin/cg-server-linux-amd64
chmod 600 setup.linux.cf
ss -ltnp 'sport = :19032'
```

确认哈希与 Windows 输出一致、端口空闲后启动：

```bash
./bin/cg-server-linux-amd64 -f setup.linux.cf
```

核对启动日志中的配置文件、监听地址、数据库独占运行权和固定 NPC 生成信息。客户端连接服务器地址及实际游戏端口，例如 `192.168.0.201:19032`。按访问范围配置防火墙。

### 3. 停服与升级

前台按 `Ctrl+C`。Linux 后台运行时，核实进程号后执行 `kill -TERM <PID>`。等待存档和待处理任务完成，确认进程退出、端口释放后再替换二进制文件。升级时核对增量 SQL 和配套资源，保留已有配置与运行数据。

## 许可证与授权范围 / License and scope

Copyright (c) 2026 dsc1025

本项目对下列原创内容采用 [MIT + NO CLAUDE License（MITNC-1.0）](LICENSE)。授权仅涵盖 dsc1025 有权许可的原创 Go 服务端代码（`cmd/`、`internal/`）、自研工具及项目文档。遵守许可证条款的个人和企业可使用、修改、分发和销售这些内容。第 2 节定义的排除方（包括 Anthropic）不获得授权。再分发时须保留规定的声明，衍生作品也须遵守第 2 节。

授权范围不含旧版 C 源码（`src/`）、原版游戏资源和数据（包括 `data/` 中的游戏数据）、第三方代码及依赖，也不含任何权属未明确的逆向重建内容。上述排除适用于所有目录。第三方内容遵循各自的许可条款。

[MITNC-1.0](LICENSE) covers only the original Go server code in `cmd/` and `internal/`, project tools, and documentation that dsc1025 has the right to license. It permits commercial use subject to its terms. Section 2 excludes Anthropic and the other parties defined there. Redistributors must retain the required notices. Section 2 also applies to derivative works.

Excluded throughout the repository are the legacy C source in `src/`, original game assets and data (including game data in `data/`), third-party code and dependencies, and any reverse-engineered material with unresolved rights. Third-party materials remain subject to their respective licenses.
