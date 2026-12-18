# CG 服务端交接 · 家用 Windows 环境

目标是在家恢复 Codex 项目上下文，先在 Windows 本地调试 Go 服务端，按需交叉编译到 Debian 13 amd64。本文按当前工作区静态核对，未在新机器上安装、连接或部署。以下命令由使用者按需执行。

**离开前优先检查三件事**

- 带齐当前工作区的本地修改、隐藏目录和被忽略的资源。仅克隆仓库可能缺文件。
- 三个项目技能随 Git 获取。七个全局 Go 技能可按第 2 节从 GitHub 安装，需要精确复现原机时携带原机的七个完整目录。需要逆向时再携带 REA、Ghidra、JDK 和 Node。
- 确认回家后能否通过授权网络访问 201。若不能，提前准备独立本地测试库所需的结构与脱敏测试数据。不要带生产库、登录凭据或整个 `~/.codex`。

## 1. 迁移清单

建议复用 `C:\Work\CG`。换盘符时同步检查项目规则、Codex 工作区路径和客户端资源路径。下文 `~` 表示当前 Windows 用户目录。

| 来源 | 在家放置及用途 |
|---|---|
| `C:\Work\CG\cg-server` | 主工作区。保留 `cmd/`、`internal/`、`go.mod`、`go.sum`、`src/`、`sql/`、CSV 和项目说明。Go 独立重写，C 仅作行为对照，不链接或调用 C 业务 |
| `cg-server\.agents\skills\` | 三个项目技能的 `SKILL.md` 和 `agents/openai.yaml` 均已纳入 Git。在家克隆或拉取包含这些文件的分支即可，无需另装到全局目录 |
| `cg-server\agents.md` | 项目规则仍被 Git 忽略，含本机连接信息，单独迁移前脱敏 |
| `cg-server\data\`、`cg-server\store\` | 保留相对目录结构，尤其是 `data/map`、`data/npc`、`data/material_map`、`store/dungeon`、`store/house` 和配置引用的文本。使用独立测试状态，避免覆盖已有数据 |
| `cgmsv.cf`、`setup.cf` | 以脱敏后的完整配置为基础，在目标机器单独填入测试参数。若已有 `msg.yml` 一并核对 |
| `~\.codex\AGENTS.md` | 用户级工作边界。与家中已有规则逐项合并，避免覆盖。仓库实际文件名为小写 `agents.md`，在区分大小写的系统上确认 Codex 能识别 `AGENTS.md` |
| `~\.codex\skills\` | 按第 2 节安装七个全局技能，保留各自的引用文件和手动调用策略 |
| `C:\Work\CG\cgmsv_26.8d` | 原版服务端对照资料，仅逆向核对时需要 |
| `C:\Work\CG\CrossGate`、`C:\Work\CG\cg-client` | 旧客户端与资源、新 Rust 客户端。新客户端另有 `.agents/skills/cg-client-rust`，不属于 Go 服务端依赖 |

本仓库 [.gitignore](.gitignore) 包含 `agents.md`、`map`、`npc`、`store`、`bin`、`.vscode`。**忽略清单不代表这些目录都可丢弃。** 家中已有同名项目时，先比对本地修改，不做镜像删除。配置、账号和密钥通过独立安全渠道管理，尤其检查 `setup.cf`、`agents.md`、`sql/user.sql` 和 `sql/modify.sql`，不要公开提交。

## 2. 恢复 Codex

在家登录 Codex，打开 **cg-server 根目录**，确认工作区可信后新开会话。原电脑的会话授权、记忆与任务进度不能靠复制技能恢复。

| 仓库技能 | 何时读取 |
|---|---|
| [cg-server-go](.agents/skills/cg-server-go/SKILL.md) | Go 工程入口、模块职责、并发、存档和平台约束 |
| [cg-server-compatibility](.agents/skills/cg-server-compatibility/SKILL.md) | 原版、现有 C、已确认修正和 Go 行为对照，资产、锁、失败恢复 |
| [cg-server-protocol](.agents/skills/cg-server-protocol/SKILL.md) | TCP 长连接、分帧、编码、压缩、登录和世界协议 |

### 调用策略 · 全局手动，项目自动

每个技能的调用策略保存在其目录内的 `agents/openai.yaml`。项目策略随 Git 获取，全局策略在安装后核对。以下范围仅覆盖本项目使用的 10 个技能。

| 层级 | 目录 | `policy.allow_implicit_invocation` | 使用方式 |
|---|---|---|---|
| 项目自动（上表 3 个） | `.agents/skills/<技能名>/` | `true` | 在 cg-server 工作区按任务描述匹配，可自动选用相关技能，无需每次点名 |
| 全局手动（下表 7 个） | `~/.codex/skills/<技能名>/` | `false` | 直接调用时显式点名，例如 `$go-concurrency-review 检查存档队列的并发安全` |

项目技能可以按自身说明读取全局规范作为参考。例如迁移登录协议时，项目协议技能可自动匹配；涉及存档事务时，项目技能可按需查阅 `golang-database/SKILL.md`。这不会开启全局技能的自动调用，也不会授予构建、测试、部署或数据库操作权限。

### 全局 Go 技能的版本与下载

下表记录原机安装版本。`go` 的版本来自 `.claude-plugin/plugin.json`，其余六个来自 `SKILL.md` 的 `metadata.version`。链接指向 GitHub 主分支，下载内容可能已更新。技能版本号不一定对应仓库标签。

| 全局手动技能 | 原机版本 | GitHub 仓库 | 解压后要取的子目录 | 用途 |
|---|---|---|---|---|
| `go` | 1.1.0 | [spf13/go-skills](https://github.com/spf13/go-skills) | `go/` | Go 基础编码规范 |
| `go-architecture-review` | 1.3.0 | [eduardo-sl/go-agent-skills](https://github.com/eduardo-sl/go-agent-skills) | `skills/go-architecture-review/` | 包依赖、职责与接口审查 |
| `go-concurrency-review` | 1.8.0 | [eduardo-sl/go-agent-skills](https://github.com/eduardo-sl/go-agent-skills) | `skills/go-concurrency-review/` | 并发、锁顺序与队列 |
| `golang-database` | 1.3.2 | [samber/cc-skills-golang](https://github.com/samber/cc-skills-golang) | `skills/golang-database/` | MySQL 连接池、事务与重试 |
| `golang-testing` | 1.4.0 | [samber/cc-skills-golang](https://github.com/samber/cc-skills-golang) | `skills/golang-testing/` | 回归测试与异常路径 |
| `golang-benchmark` | 1.3.2 | [samber/cc-skills-golang](https://github.com/samber/cc-skills-golang) | `skills/golang-benchmark/` | 性能基准与可重复测量 |
| `golang-performance` | 1.3.2 | [samber/cc-skills-golang](https://github.com/samber/cc-skills-golang) | `skills/golang-performance/` | 热点定位与性能优化 |

### Windows 安装方法

1. 在项目目录外下载并解压三个 ZIP，每个仓库只需下载一次。[go-skills ZIP](https://github.com/spf13/go-skills/archive/refs/heads/main.zip) · [go-agent-skills ZIP](https://github.com/eduardo-sl/go-agent-skills/archive/refs/heads/main.zip) · [cc-skills-golang ZIP](https://github.com/samber/cc-skills-golang/archive/refs/heads/main.zip)
2. 打开各自解压出的 `*-main` 目录，按上表检查技能名称、版本和引用文件。若需要与原机完全一致，优先复制原机七个完整技能目录，保留本地适配。仅凭版本号无法确认内容完全一致。
3. 在资源管理器打开 `%USERPROFILE%\.codex\skills`，缺少目录时创建。只复制上表列出的七个子目录，保留内部的 `references/`、`assets/` 等文件。以数据库技能为例，最终路径应为 `%USERPROFILE%\.codex\skills\golang-database\SKILL.md`。已有同名目录时先比对，避免覆盖本地修改。
4. 逐个检查全局技能的 `agents/openai.yaml`。缺少时创建该目录及文件。已有文件时合并下面的字段，保留其他设置，同一文件只保留一个 `policy` 节点。

~~~yaml
policy:
  allow_implicit_invocation: false
~~~

5. 仓库内三个项目技能保持 Git 自带的配置。不要将上面的全局策略批量写入 `.agents/skills/`。

~~~yaml
policy:
  allow_implicit_invocation: true
~~~

### 换机后核对路径与调用策略

在项目根目录执行以下只读检查。项目技能缺失时，先核对所拉取的分支是否包含这六个文件。全局技能缺失时按上节补装。

~~~powershell
Set-Location C:\Work\CG\cg-server
$project = 'cg-server-go','cg-server-compatibility','cg-server-protocol'
$shared = 'go','go-architecture-review','go-concurrency-review','golang-database',
          'golang-testing','golang-benchmark','golang-performance'
$paths = @('agents.md', "$HOME\.codex\AGENTS.md", 'go.mod','go.sum','cgmsv.cf',
           'setup.cf','data\map','data\npc','data\material_map','store')
foreach ($s in $project) {
    $paths += ".agents\skills\$s\SKILL.md", ".agents\skills\$s\agents\openai.yaml"
}
foreach ($s in $shared) {
    $paths += "$HOME\.codex\skills\$s\SKILL.md", "$HOME\.codex\skills\$s\agents\openai.yaml"
}
$paths | Where-Object { -not (Test-Path -LiteralPath $_) }
foreach ($s in ($project + $shared)) {
    $isProject = $s -in $project
    $root = if ($isProject) { '.agents\skills' } else { "$HOME\.codex\skills" }
    $yaml = Join-Path $root "$s\agents\openai.yaml"
    if (Test-Path -LiteralPath $yaml) {
        $expected = $isProject.ToString().ToLowerInvariant()
        if (-not (Select-String -LiteralPath $yaml -Pattern "^\s*allow_implicit_invocation:\s*$expected\s*$" -Quiet)) {
            Write-Warning "$s 应配置 allow_implicit_invocation: $expected"
        }
    }
}
~~~

无输出表示路径和策略行符合预期。再开新会话，分别用普通项目请求和显式点名的全局技能验证匹配。全局手动技能未出现在自动候选列表中时，先检查能否显式调用。

## 3. 可选的 REA + Ghidra

仅编译和调试 Go 可以跳过。原机工具根目录为 `C:\Users\ding\.codex\tools\reverse`。迁移下面四个目录，保留 REA 的 `node_modules`，确认各程序来源可信。若更换操作系统或 CPU 架构，改用匹配平台的发行包。

把以下配置合并到家中 `~\.codex\config.toml`。将每处 `HOME_USER` 换成实际 Windows 用户目录名。已有同名 TOML 表时编辑原表，勿重复追加。不要复制整份用户配置、认证文件、历史或原机自动审批设置。

~~~toml
[mcp_servers.rea]
command = 'C:\Users\HOME_USER\.codex\tools\reverse\node-v24.22.2-win-x64\node.exe'
args = ['C:\Users\HOME_USER\.codex\tools\reverse\rea-7.2.0\node_modules\rea-agents\scripts\rea.mjs', 'mcp']
startup_timeout_sec = 30
tool_timeout_sec = 900

[mcp_servers.rea.env]
GHIDRA_INSTALL_DIR = 'C:\Users\HOME_USER\.codex\tools\reverse\ghidra_12.2_PUBLIC'
JAVA_HOME = 'C:\Users\HOME_USER\.codex\tools\reverse\jdk-25.0.5.1+2'
REA_ANALYSIS_PROVIDER = 'ghidra'
~~~

重新打开 Codex，查看 REA 工具是否出现。排障先核对 `node.exe`、`rea.mjs`、`JAVA_HOME\bin\java.exe` 和 Ghidra 安装根目录。工具可见之后，如需实际分析，再用获准的本地样本验证。

## 4. Windows 开发环境清单

下表记录原机配置，供家中电脑逐项对照。路径中的 `%USERPROFILE%` 使用家中登录用户的目录，原机为 `C:\Users\ding`。

### 系统与工具

| 项目 | 原机版本或设置 | 路径与说明 |
|---|---|---|
| Windows | 25H2，x64，系统版本 26200.8037 | Go 本地目标为 `windows/amd64` |
| 项目根目录 | `C:\Work\CG\cg-server` | 启动和调试的工作目录，入口为 `./cmd/cg-server` |
| Go SDK | **1.27.3** | `C:\Program Files\Go`，其中 `bin` 包含 `go.exe` 和 `gofmt.exe` |
| Git for Windows | 2.45.1.windows.1 | `C:\Program Files\Git\cmd\git.exe` |
| Windows OpenSSH 客户端 | 9.5p2 | `C:\Windows\System32\OpenSSH\ssh.exe`，用户配置为 `%USERPROFILE%\.ssh\config` |
| PowerShell | 7.7.0 | 本次 Codex 会话内置的 PowerShell 版本，未核实独立终端版本 |
| VS Code 与调试工具 | 项目 `.vscode/settings.json` 为空对象，未见 `launch.json` | 当前 PATH 未找到 `code`、`dlv`、`gopls` 或 `gcc`，未确认编辑器插件和断点调试配置 |
| Linux 交叉编译目标 | Debian 13，`linux/amd64` | 仅交叉编译窗口设置 `CGO_ENABLED=0`，详见第 6 节 |

### Go 环境变量

| 项目 | 原机值 | 设置来源 |
|---|---|---|
| 系统 PATH 相关条目 | `C:\Program Files\Go\bin`、`C:\Program Files\Git\cmd`、`C:\Windows\System32\OpenSSH\` | 保留家中已有的其他 PATH 条目 |
| 用户 PATH 相关条目 | `%USERPROFILE%\go\bin` | 用户安装的 Go 工具目录 |
| `GOPATH` | `%USERPROFILE%\go` | 用户环境变量 |
| `GOPROXY` | `https://proxy.golang.org,direct` | Go SDK 的 `go.env` 默认值 |
| `GOSUMDB` | `sum.golang.org` | Go SDK 的 `go.env` 默认值 |
| `GOTOOLCHAIN` | `auto` | Go SDK 的 `go.env` 默认值 |
| `GOROOT`、`GOBIN`、`GOMODCACHE`、`GOFLAGS`、`GOWORK` | 未显式设置 | 使用工具链默认行为 |
| `GOOS`、`GOARCH`、`GOAMD64`、`CGO_ENABLED`、`CC` | 原机当前会话未显式设置 | 避免把 Linux 交叉编译变量永久写入 Windows 用户环境 |

原机未发现用户级 `%APPDATA%\go\env` 覆盖文件。家中若已有自定义配置，需核对其是否覆盖上表默认值。

### 项目依赖

模块名为 `github.com/dsc1025/cg-server`。[go.mod](go.mod) 声明的 Go 版本为 `1.27.0`，原机安装的 SDK 为 `1.27.3`。两台电脑使用同一份 `go.mod` 和 [go.sum](go.sum)。

| 模块 | 版本 | 依赖类型 |
|---|---|---|
| `github.com/go-sql-driver/mysql` | v1.9.3 | 直接 |
| `golang.org/x/text` | v0.34.0 | 直接 |
| `gopkg.in/yaml.v3` | v3.0.1 | 直接 |
| `filippo.io/edwards25519` | v1.1.0 | 间接 |

Codex 技能及调用策略见第 2 节，REA、Ghidra、JDK 和 Node 见第 3 节，MySQL 见第 5 节。日常构建与测试命令见 [readme.md](readme.md)。

## 5. 选择数据库与配置

**优先使用独立测试库和只拥有该库权限的账号。** 登录、建角、传送检查点和退出会操作数据库。游戏服务端直连 MySQL，不依赖 SSH 隧道。以下 `cgmsv_go` 仅为建议名称，未确认已建库。

| 运行位置 | MySQL 位置 | dbservname | dbport |
|---|---|---|---|
| 家中 Windows | 本机独立测试库 | 127.0.0.1 | 3306 |
| Debian 201 | 同机独立测试库 | 127.0.0.1 | 3306 |

Windows 本地调试可使用本机独立测试库。原机 Windows 有 MySQL 5.7.44 的安装记录，未验证家中版本或完整兼容性。新空库先审阅 [sql/init.sql](sql/init.sql)，再按差异审阅 [sql/modify.sql](sql/modify.sql)。后者含账号写入语句，不能整份盲跑。启用注册时核对 `tbl_registration_quota`。数据库操作由用户执行，后续获准的 SQL 变更只追加到 `sql/modify.sql`。

### 配置文件的覆盖顺序

- 从项目根目录加载 `cgmsv.cf`。默认另读 `setup.cf`，`-f` 只替换后者。加载器优先尝试“文件名.短主机名”，读取失败才回到指定文件。主机配置必须是完整文件。
- 当前 [setup.cf](setup.cf) 的数据库与游戏端口重复，后出现的值生效。末尾为 `127.0.0.1:3306`、`cg_verify_utf8mb4_20261110`、游戏端口 `19032`。不要只改文件开头。解析器会移除空格和制表符，并按等号切分，留意凭据格式。
- 准备独立的完整 `setup.home.cf`，保留资源、队列和网络设置，每个数据库键只留一个有效值。下面示例使用本机 MySQL，账号密码占位符必须替换。私有文件不要提交。

~~~ini
dbservname=127.0.0.1
dbport=3306
dbusername=TEST_USER
dbpassword=TEST_PASSWORD
dbdatabasename=cgmsv_go
dbcharset=utf8mb4
topdir=.
port=19032
~~~

启动前核对目标库及账号授权。若已安装 MySQL 命令行，可在游戏服务端所在机器执行以下只读检查。

~~~powershell
mysql -h 127.0.0.1 -P 3306 -u TEST_USER -p cgmsv_go -e "SELECT @@hostname, VERSION(), DATABASE(), CURRENT_USER(); SHOW GRANTS;"
~~~

确认库名、主机和权限正确后再启动。启动时 [CheckSchema](internal/storage/readiness.go) 通过 LIMIT 0 检查部分表和列，不能证明真实存档正常。当前上游地址为 `127.0.0.1:7878`，与 MySQL 连接无关。

### 可选管理操作 · SQL 工具专用 SSH 隧道

**在家访问 201 的前提**是已有可用的授权内网或 VPN 路由。`192.168.0.201` 是私网地址，家中同网段可能指向另一台机器。先核对目标和 SSH 主机指纹，勿把 MySQL 暴露到公网。原机的 `local` 是 SSH 别名。确认路由和身份后，在家中 `~\.ssh\config` 合并以下条目，使用本机已授权的 SSH 密钥。

~~~text
Host local
    HostName 192.168.0.201
    User cg
~~~

仅在使用 SQL 工具管理 201 上的 MySQL 时，在独立 PowerShell 窗口建立转发。SQL 工具连接 `127.0.0.1:13306`，修改前核对目标主机和库名。管理结束后按 Ctrl+C 关闭隧道，不影响直连数据库的游戏服务端。

~~~powershell
ssh -N -o ExitOnForwardFailure=yes -L 127.0.0.1:13306:127.0.0.1:3306 cg@local
~~~

## 6. 启动与交叉编译

Windows 从项目根目录启动。游戏客户端连接 `127.0.0.1:19032`。服务端使用空主机地址监听，可能接受其他网卡连接，家用测试时限制防火墙入站范围。

~~~powershell
go run ./cmd/cg-server -f setup.home.cf
~~~

看到监听提示后再连接客户端，停止时按 Ctrl+C 并等待进程退出。若出现 1045，检查实际目标库账号、密码及来源授权。若出现缺表或缺列，先核对实际选中的配置和库名。

**交叉编译**在新开的 PowerShell 窗口执行，完成后关闭该窗口，避免影响后续 Windows 调试。若已有同名产物，先选择其他输出名。

~~~powershell
Set-Location C:\Work\CG\cg-server
New-Item -ItemType Directory -Path .\bin -Force | Out-Null
$env:GOOS = 'linux'
$env:GOARCH = 'amd64'
$env:CGO_ENABLED = '0'
go build -o ./bin/cg-server-linux-amd64 ./cmd/cg-server
Get-FileHash ./bin/cg-server-linux-amd64 -Algorithm SHA256
~~~

201 现有服务目录约定为 `~/cg`。测试建议另用 `~/cg-go-test`，先确认空闲端口，例如 19033。经确认后用 `sftp cg@local` 上传到独立目录，核对 SHA256、执行权限和资源路径大小写。随附 `cgmsv.cf`、完整 `setup.linux.cf`、`data/` 及测试用 `store/`。同机 MySQL 使用 3306，无需 SSH 隧道。不要覆盖旧服务、复用生产库或停止已有进程。

~~~bash
cd ~/cg-go-test
sha256sum ./bin/cg-server-linux-amd64
chmod u+x ./bin/cg-server-linux-amd64
./bin/cg-server-linux-amd64 -f setup.linux.cf
~~~

## 7. 接续工作

以 [服务端架构重构需求拆分.csv](服务端架构重构需求拆分.csv) 的执行序、执行状态、验收状态和实际结果为准。交接时停在 **G7.7 M2 模拟验证完成，待实机**，G8.1 未开始。此前 G4 双平台回环和数据库只读记录不能替代 G7 实机验收。

- [ ] 使用独立测试库，原客户端建角、旧角色登录、同图双端观察、移动、阻挡和连续传送。
- [ ] 退出、断网后快速重登、空闲后首登，逐项核对角色锁、位置、装备属性、背包、银行、宠物及未开放字段。
- [ ] 分开记录模拟结果与真实环境结果。组队、遇敌、NPC、交易和宠物驱动按 CSV 对应阶段继续联测，不提前标为通过。

可将以下内容发给家里新开的 Codex 会话。

> 阅读 handoff.md、用户级和项目级 AGENTS.md，核对三个项目技能、七个共享 Go 技能、Go 配置、资源路径及需求 CSV。先只读检查并报告缺失项，保持 G7 暂停，不进入 G8。Go 独立重写，参考 C 已实现行为，排除 Lua 和 Hook。未经本次明确授权，不构建、运行、测试、安装、远程连接、上传、改库或改文件。不要创建备份，不输出凭据。
