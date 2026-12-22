package app

import (
	"context"
	"fmt"
	"io"
	"log"
	"os"
	"os/signal"
	"path/filepath"
	"syscall"

	"time"

	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/messages"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
)

type settings struct {
	started  time.Time
	events   eventLog
	data     *resource.Data
	store    *storage.Store
	shortcut *storage.Store
	primary  config.Primary
	setup    config.Setup
	runtime  config.Runtime
	messages messages.Catalog
}

func Main(args []string, stdout, stderr io.Writer) int {
	if err := run(args, stdout, serve); err != nil {
		fmt.Fprintln(stderr, "cg-server [错误]", err)
		return 1
	}
	return 0
}

func run(args []string, stdout io.Writer, start func(settings, io.Writer) error) error {
	if len(args) == 0 {
		return fmt.Errorf("missing program name")
	}
	started := time.Now()
	raw := messages.Load("msg.yml")
	p, err := config.LoadPrimary("cgmsv.cf")
	if err != nil {
		return fmt.Errorf("读取 cgmsv.cf 失败：%w", err)
	}
	o, err := config.Parse(args[1:])
	if err != nil {
		return err
	}
	if o.Usage {
		_, err = fmt.Fprintf(stdout, "Usage: %s [d:f:e:h]\n          [-d debuglevel]        default value is 0\n          [-f configfilename]    default value is setup.cf\n          [-e outputfilename]    export msg.yml to outputfilename\n", filepath.Base(args[0]))
		return err
	}
	if o.Dump {
		return messages.Export(o.Export)
	}
	host, _ := os.Hostname()
	s, err := config.LoadSetup(o.Setup, host, o.Debug)
	if err != nil {
		return fmt.Errorf("加载服务配置失败：%w", err)
	}
	cfg, err := p.Runtime(s)
	if err != nil {
		return fmt.Errorf("加载服务配置失败：%w", err)
	}
	return start(settings{started: started, primary: p, setup: s, runtime: cfg, messages: raw}, stdout)
}

func serve(cfg settings, stdout io.Writer) error {
	cfg.events = eventLog{log.New(stdout, "", log.LstdFlags)}
	cfg.events.print("[启动] 配置 %q，系统消息 %d 条，耗时 %s", cfg.setup.Path, len(cfg.messages), elapsed(cfg.started))
	err := withLifetime(func(l *lifetime) error {
		ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
		l.own(func() (bool, error) { stop(); return true, nil })
		if err := ctx.Err(); err != nil {
			return err
		}
		c, err := networkConfig(cfg.setup)
		if err != nil {
			return fmt.Errorf("网络配置无效：%w", err)
		}
		cfg.events.print("[资源] 开始加载游戏数据")
		var catalog resource.Catalog
		src := cfg.sources()
		begin := time.Now()
		src.Loaded = cfg.events.resourceProgress()
		if err = catalog.Reload(src); err != nil {
			return fmt.Errorf("资源加载失败：%w", err)
		}
		l.own(func() (bool, error) { catalog.Close(); return true, nil })
		cfg.data = catalog.Current()
		cfg.events.print("[资源] 称号 %d，坐骑 %d，加载总耗时 %s", len(cfg.data.Growth.Titles), len(cfg.data.Growth.Rides), elapsed(begin))
		if n := cfg.data.ProblemCount(); n > 0 {
			cfg.events.print("[警告] %d 项资源未正常加载，已按原有策略跳过或降级", n)
		}
		db, err := databaseConfig(cfg.setup)
		if err != nil {
			return fmt.Errorf("数据库配置无效：%w", err)
		}
		port := db.Port
		if port <= 0 {
			port = 3306
		}
		cfg.events.print("[数据库] 正在连接 MySQL %s:%d/%s，字符集 %s", db.Host, port, db.Database, db.Charset)
		begin = time.Now()
		pool, err := storage.Open(ctx, db)
		if err != nil {
			return fmt.Errorf("MySQL 连接失败：%w", err)
		}
		l.own(func() (bool, error) { return true, pool.Close() })
		cfg.events.print("[数据库] MySQL 连接成功，耗时 %s", elapsed(begin))
		begin = time.Now()
		if err = pool.CheckSchema(ctx); err != nil {
			return fmt.Errorf("数据库结构检查失败：%w", err)
		}
		cfg.events.print("[数据库] 必要表和字段检查通过，耗时 %s", elapsed(begin))
		cfg.store = pool
		shortcuts, err := storage.OpenShortcuts(db)
		if err != nil {
			return fmt.Errorf("快捷栏数据库配置失败：%w", err)
		}
		l.own(func() (bool, error) { return true, shortcuts.Close() })
		cfg.shortcut = shortcuts
		return runServer(ctx, cfg, c, stdout)
	}, time.Sleep)
	if err == nil {
		cfg.events.print("[关闭] 服务已停止，资源及数据库连接已释放")
	}
	return err
}
