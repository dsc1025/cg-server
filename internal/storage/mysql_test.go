package storage

import (
	"context"
	"database/sql"
	"database/sql/driver"
	"errors"
	"testing"
)

type probe struct {
	script                             *script
	opens, closed, rollbacks, commits  int
	connectErr, commitErr, rollbackErr error
}
type testConn struct{ p *probe }

func (p *probe) Driver() driver.Driver { return nil }
func (p *probe) Connect(context.Context) (driver.Conn, error) {
	p.opens++
	if p.connectErr != nil {
		return nil, p.connectErr
	}
	return &testConn{p}, nil
}
func (c *testConn) Close() error                        { c.p.closed++; return nil }
func (c *testConn) Prepare(string) (driver.Stmt, error) { return nil, driver.ErrSkip }
func (c *testConn) Begin() (driver.Tx, error)           { return c, nil }
func (c *testConn) Commit() error                       { c.p.commits++; return c.p.commitErr }
func (c *testConn) Rollback() error                     { c.p.rollbacks++; return c.p.rollbackErr }
func TestPool(t *testing.T) {
	ctx := t.Context()
	fault := errors.New("injected")
	p := &probe{connectErr: fault}
	if _, e := openPool(ctx, p); !errors.Is(e, fault) {
		t.Fatal(e)
	}
	p.connectErr = nil
	s, e := openPool(ctx, p)
	if e != nil {
		t.Fatal(e)
	}
	defer s.Close()
	ok := func(*sql.Tx) error { return nil }
	bad := func(*sql.Tx) error { return fault }
	if e = s.transaction(ctx, bad); !errors.Is(e, fault) || p.rollbacks != 1 || p.commits != 0 {
		t.Fatal(e)
	}
	p.commitErr = fault
	if e = s.transaction(ctx, ok); !errors.Is(e, ErrUncertain) || p.closed != 1 {
		t.Fatal(e, p)
	}
	p.commitErr = nil
	p.rollbackErr = fault
	if e = s.transaction(ctx, bad); !errors.Is(e, ErrUncertain) || p.closed != 2 {
		t.Fatal(e, p)
	}
	if e = s.transaction(ctx, ok); e != nil || p.opens != 4 || s.db.Stats().InUse != 0 {
		t.Fatal(e, p)
	}
}
func TestMySQLConfig(t *testing.T) {
	c := MySQL{Host: "localhost", User: "test", Database: "cg", Charset: "utf8mb4"}
	if _, e := c.connector(); e != nil {
		t.Fatal(e)
	}
	c.Port = 65536
	if _, e := c.connector(); e == nil {
		t.Fatal("invalid port")
	}
	c.Port = 0
	c.Charset = "utf8; bad"
	if _, e := c.connector(); e == nil {
		t.Fatal("invalid charset")
	}
}
