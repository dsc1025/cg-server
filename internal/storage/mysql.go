package storage

import (
	"context"
	"database/sql"
	"database/sql/driver"
	"errors"
	"fmt"
	"github.com/go-sql-driver/mysql"
	"net"
	"strconv"
	"strings"
	"time"
)

type MySQL struct {
	Host, User, Password, Database, Charset string
	Port                                    int32
}

func (c MySQL) connector() (driver.Connector, error) {
	cfg, err := c.driverConfig()
	if err != nil {
		return nil, err
	}
	return mysql.NewConnector(cfg)
}

func (c MySQL) driverConfig() (*mysql.Config, error) {
	if c.Host == "" || c.User == "" || c.Database == "" || c.Charset == "" || c.Port > 65535 || strings.Trim(c.Charset, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != "" {
		return nil, errors.New("invalid MySQL configuration")
	}
	if c.Port <= 0 {
		c.Port = 3306
	}
	cfg := mysql.NewConfig()
	cfg.Net = "tcp"
	cfg.Addr = net.JoinHostPort(c.Host, strconv.Itoa(int(c.Port)))
	cfg.User = c.User
	cfg.Passwd = c.Password
	cfg.DBName = c.Database
	cfg.ClientFoundRows = true
	cfg.Timeout = 10 * time.Second
	cfg.ReadTimeout = 7 * 24 * time.Hour
	cfg.WriteTimeout = cfg.ReadTimeout
	cfg.Params = map[string]string{"autocommit": "1"}
	if err := cfg.Apply(mysql.Charset(c.Charset, "")); err != nil {
		return nil, err
	}
	return cfg, nil
}

type Store struct{ db *sql.DB }

func Open(ctx context.Context, c MySQL) (*Store, error) {
	connector, e := c.connector()
	if e != nil {
		return nil, e
	}
	return openPool(ctx, connector)
}
func openPool(ctx context.Context, connector driver.Connector) (*Store, error) {
	db := sql.OpenDB(connector)
	db.SetMaxOpenConns(5) // Four workers and one pinned instance connection.
	db.SetMaxIdleConns(4)
	db.SetConnMaxIdleTime(5 * time.Minute)
	db.SetConnMaxLifetime(time.Hour)
	if err := db.PingContext(ctx); err != nil {
		db.Close()
		return nil, fmt.Errorf("MySQL ping: %w", err)
	}
	return &Store{db}, nil
}
func (s *Store) Close() error { return s.db.Close() }

var ErrUncertain = errors.New("transaction outcome unknown")

func discard(conn *sql.Conn) { _ = conn.Raw(func(any) error { return driver.ErrBadConn }) }
func (s *Store) transaction(ctx context.Context, fn func(*sql.Tx) error) (err error) {
	conn, e := s.db.Conn(ctx)
	if e != nil {
		return e
	}
	defer conn.Close()
	if e = conn.PingContext(ctx); e != nil {
		discard(conn)
		return e
	}
	tx, e := conn.BeginTx(ctx, nil)
	if e != nil {
		discard(conn)
		return e
	}
	settled := false
	defer func() {
		if !settled {
			if rollback := tx.Rollback(); rollback != nil {
				discard(conn)
				err = errors.Join(err, ErrUncertain, rollback)
			}
		}
	}()
	if err = fn(tx); err != nil {
		return err
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	if id, ok := ctx.Value(instanceKey{}).(int64); ok {
		if err = checkInstance(ctx, tx, id); err != nil {
			return err
		}
	}
	err = tx.Commit()
	settled = true
	if err != nil {
		discard(conn)
		return errors.Join(ErrUncertain, err)
	}
	return nil
}
