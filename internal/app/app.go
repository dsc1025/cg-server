package app

import (
	"context"
	"fmt"
	"io"
	"os"
	"os/signal"
	"path/filepath"

	"time"

	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/messages"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
)

type settings struct {
	data     *resource.Data
	store    *storage.Store
	primary  config.Primary
	setup    config.Setup
	runtime  config.Runtime
	messages messages.Catalog
}

func Main(args []string, stdout, stderr io.Writer) int {
	if err := run(args, stdout, serve); err != nil {
		fmt.Fprintln(stderr, "cg-server:", err)
		return 1
	}
	return 0
}

func run(args []string, stdout io.Writer, start func(settings, io.Writer) error) error {
	if len(args) == 0 {
		return fmt.Errorf("missing program name")
	}
	raw := messages.Load("msg.yml")
	p, err := config.LoadPrimary("cgmsv.cf")
	if err != nil {
		return fmt.Errorf("primary configuration: %w", err)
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
		return fmt.Errorf("setup configuration: %w", err)
	}
	cfg, err := p.Runtime(s)
	if err != nil {
		return fmt.Errorf("setup configuration: %w", err)
	}
	return start(settings{primary: p, setup: s, runtime: cfg, messages: raw}, stdout)
}

func serve(cfg settings, stdout io.Writer) error {
	return withLifetime(func(l *lifetime) error {
		ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt)
		l.own(func() (bool, error) { stop(); return true, nil })
		if err := ctx.Err(); err != nil {
			return err
		}
		c, err := networkConfig(cfg.setup)
		if err != nil {
			return err
		}
		var catalog resource.Catalog
		if err = catalog.Reload(cfg.sources()); err != nil {
			return err
		}
		l.own(func() (bool, error) { catalog.Close(); return true, nil })
		cfg.data = catalog.Current()
		db, err := databaseConfig(cfg.setup)
		if err != nil {
			return err
		}
		pool, err := storage.Open(ctx, db)
		if err != nil {
			return err
		}
		l.own(func() (bool, error) { return true, pool.Close() })
		if err = pool.CheckSchema(ctx); err != nil {
			return err
		}
		cfg.store = pool
		return runServer(ctx, cfg, c, stdout)
	}, time.Sleep)
}
